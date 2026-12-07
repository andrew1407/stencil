//! The session over an in-process pipe, driven as raw JSON-RPC against a toy handler: the
//! handshake, method errors, a cancelled request, a panicking call and a server-to-client
//! request, each leaving nothing in flight.

use std::sync::Arc;
use std::time::Duration;

use serde_json::{json, Value};
use tokio::io::{AsyncBufReadExt, AsyncWriteExt, BufReader, DuplexStream, Lines, ReadHalf, WriteHalf};

use super::{serve, Handler, McpError, RequestContext};

struct Toy;

impl Handler for Toy {
    fn info(&self) -> Value {
        json!({ "capabilities": {}, "serverInfo": { "name": "toy", "version": "0" } })
    }

    async fn handle(&self, method: &str, params: Value, cx: RequestContext) -> Result<Value, McpError> {
        match method {
            "echo" => Ok(params),
            "hang" => {
                cx.ct.cancelled().await;
                Ok(json!("cancelled"))
            }
            "boom" => panic!("a broken call"),
            "ask" => cx.peer.request("roots/list", json!({})).await,
            _ => Err(McpError::method_not_found(method)),
        }
    }
}

struct Client {
    lines: Lines<BufReader<ReadHalf<DuplexStream>>>,
    write: WriteHalf<DuplexStream>,
    session: tokio::task::JoinHandle<std::io::Result<()>>,
}

impl Client {
    fn start() -> Client {
        let (ours, theirs) = tokio::io::duplex(1 << 16);
        let (input, output) = tokio::io::split(theirs);
        let session = tokio::spawn(serve(Arc::new(Toy), input, output));
        let (read, write) = tokio::io::split(ours);
        Client { lines: BufReader::new(read).lines(), write, session }
    }

    async fn send(&mut self, message: &str) {
        self.write.write_all(format!("{message}\n").as_bytes()).await.unwrap();
    }

    async fn next(&mut self) -> Value {
        let line = tokio::time::timeout(Duration::from_secs(5), self.lines.next_line()).await;
        serde_json::from_str(&line.expect("an answer").unwrap().expect("open")).unwrap()
    }
}

#[tokio::test]
async fn ping_works_before_initialize_and_an_unknown_version_gets_the_latest() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":"p","method":"ping"}"#).await;
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": "p", "result": {} }));

    client.send(r#"{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"1999-01-01"}}"#).await;
    let init = client.next().await;
    assert_eq!(init["result"]["protocolVersion"], super::session::LATEST);
    assert_eq!(init["result"]["serverInfo"]["name"], "toy");

    client.send(r#"{"jsonrpc":"2.0","id":2,"method":"initialize","params":{"protocolVersion":"2024-11-05"}}"#).await;
    assert_eq!(client.next().await["result"]["protocolVersion"], "2024-11-05");
}

#[tokio::test]
async fn garbage_and_unknown_methods_are_json_rpc_errors() {
    let mut client = Client::start();
    client.send("{not json").await;
    assert_eq!(client.next().await["error"]["code"], McpError::PARSE_ERROR);
    client.send(r#"{"jsonrpc":"2.0","id":3,"method":"nope"}"#).await;
    let error = client.next().await;
    assert_eq!((error["id"].clone(), error["error"]["code"].clone()), (json!(3), json!(-32601)));
    client.send(r#"{"jsonrpc":"2.0","id":4,"method":"echo","params":{"a":1}}"#).await;
    assert_eq!(client.next().await["result"], json!({ "a": 1 }));
}

#[tokio::test]
async fn a_cancelled_request_is_never_answered_and_a_panic_fails_only_its_call() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":"h","method":"hang"}"#).await;
    client.send(r#"{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"h"}}"#).await;
    client.send(r#"{"jsonrpc":"2.0","id":5,"method":"boom"}"#).await;
    let failed = client.next().await;
    assert_eq!((failed["id"].clone(), failed["error"]["code"].clone()), (json!(5), json!(-32603)));
    client.send(r#"{"jsonrpc":"2.0","id":6,"method":"echo","params":7}"#).await;
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": 6, "result": 7 }));
}

#[tokio::test]
async fn a_request_of_ours_is_answered_by_the_client() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":8,"method":"ask"}"#).await;
    let asked = client.next().await;
    assert_eq!(asked["method"], "roots/list");
    let answer = json!({ "jsonrpc": "2.0", "id": asked["id"], "result": { "roots": [] } });
    client.send(&answer.to_string()).await;
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": 8, "result": { "roots": [] } }));
}

/// Closing the input cancels what still runs and ends the session within its grace.
#[tokio::test]
async fn the_end_of_input_cancels_every_running_request() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":9,"method":"hang"}"#).await;
    client.send(r#"{"jsonrpc":"2.0","id":10,"method":"echo","params":1}"#).await;
    assert_eq!(client.next().await["id"], 10, "the echo ran while the hang waits");
    client.write.shutdown().await.unwrap();
    let ended = tokio::time::timeout(Duration::from_secs(5), client.session).await;
    ended.expect("the session ended").unwrap().unwrap();
}
