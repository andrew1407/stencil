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
                cx.peer.notify("toy/cancelled", params);
                Ok(json!("cancelled"))
            }
            "slow" => {
                tokio::time::sleep(Duration::from_millis(200)).await;
                Ok(json!("slow"))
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
        self.send_bytes(message.as_bytes()).await;
    }

    async fn send_bytes(&mut self, message: &[u8]) {
        self.write.write_all(message).await.unwrap();
        self.write.write_all(b"\n").await.unwrap();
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
    client.send(r#"{"jsonrpc":"2.0","id":3,"method":"initialize","params":{"protocolVersion":"2026-07-28"}}"#).await;
    assert_eq!(client.next().await["result"]["protocolVersion"], super::session::LATEST, "a revision it does not implement");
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

/// Neither ends the session: bytes that are not UTF-8 fail as a parse error, and a line past
/// the bound is skipped unbuffered and refused.
#[tokio::test]
async fn a_line_that_is_not_text_or_is_too_long_fails_alone() {
    let mut client = Client::start();
    client.send_bytes(b"{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"\xff\xfe\"}").await;
    let refused = client.next().await;
    assert_eq!((refused["id"].clone(), refused["error"]["code"].clone()), (Value::Null, json!(-32700)));

    let feed = tokio::spawn(async move {
        client.send_bytes(&vec![b' '; super::lines::MAX_LINE_BYTES + 1]).await;
        client.send(r#"{"jsonrpc":"2.0","id":2,"method":"echo","params":2}"#).await;
        client
    });
    let mut client = tokio::time::timeout(Duration::from_secs(30), feed).await.expect("read on").unwrap();
    let refused = client.next().await;
    assert_eq!(refused["error"], json!({ "code": -32600, "message": "message too long" }));
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": 2, "result": 2 }));
}

#[tokio::test]
async fn a_cancelled_request_is_never_answered_and_a_panic_fails_only_its_call() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":"h","method":"hang"}"#).await;
    client.send(r#"{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"h"}}"#).await;
    assert_eq!(client.next().await["method"], "toy/cancelled", "the cancel reached the call");
    client.send(r#"{"jsonrpc":"2.0","id":5,"method":"boom"}"#).await;
    let failed = client.next().await;
    assert_eq!((failed["id"].clone(), failed["error"]["code"].clone()), (json!(5), json!(-32603)));
    client.send(r#"{"jsonrpc":"2.0","id":6,"method":"echo","params":7}"#).await;
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": 6, "result": 7 }));
}

/// An id still running is refused to a second request, so the first keeps its cancel flag.
#[tokio::test]
async fn a_request_under_a_running_id_is_refused_and_the_first_stays_cancellable() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":"h","method":"hang","params":"first"}"#).await;
    client.send(r#"{"jsonrpc":"2.0","id":"h","method":"echo","params":"second"}"#).await;
    let refused = client.next().await;
    assert_eq!((refused["id"].clone(), refused["error"]["code"].clone()), (json!("h"), json!(-32600)));
    client.send(r#"{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"h"}}"#).await;
    let cancelled = client.next().await;
    assert_eq!((cancelled["method"].clone(), cancelled["params"].clone()), (json!("toy/cancelled"), json!("first")));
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

/// Closing the input answers a call that finishes within the grace; one still running after it
/// is cancelled and never answered, and the session ends. Paused time: the grace and the slow
/// call's sleep elapse in order, never against a loaded machine's clock.
#[tokio::test(start_paused = true)]
async fn the_end_of_input_answers_calls_finishing_in_the_grace_and_cancels_the_rest() {
    let mut client = Client::start();
    client.send(r#"{"jsonrpc":"2.0","id":9,"method":"hang"}"#).await;
    client.send(r#"{"jsonrpc":"2.0","id":10,"method":"echo","params":1}"#).await;
    assert_eq!(client.next().await["id"], 10, "the echo ran while the hang waits");
    client.send(r#"{"jsonrpc":"2.0","id":11,"method":"slow"}"#).await;
    client.write.shutdown().await.unwrap();
    assert_eq!(client.next().await, json!({ "jsonrpc": "2.0", "id": 11, "result": "slow" }));
    let ended = tokio::time::timeout(Duration::from_secs(5), client.session).await;
    ended.expect("the session ended").unwrap().unwrap();
    while let Ok(Some(line)) = client.lines.next_line().await {
        let message: Value = serde_json::from_str(&line).unwrap();
        assert_ne!(message["id"], 9, "the call cancelled at the end is never answered: {message}");
    }
}

/// Every prefix of each message and every byte of it swapped for a boundary value, one line
/// each: the session outlives them all, and every line it writes is a JSON-RPC message.
#[tokio::test]
async fn cut_and_corrupted_messages_never_end_the_session() {
    let messages = [
        r#"{"jsonrpc":"2.0","id":1,"method":"echo","params":{"_meta":{"progressToken":7}}}"#,
        r#"{"jsonrpc":"2.0","id":2,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{}}}"#,
        r#"{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":1}}"#,
        r#"{"jsonrpc":"2.0","id":1,"result":{"roots":[]}}"#,
    ];
    let mut lines: Vec<Vec<u8>> = Vec::new();
    for message in messages.map(str::as_bytes) {
        lines.extend((0..message.len()).map(|cut| message[..cut].to_vec()));
        for at in 0..message.len() {
            lines.extend([0x00, b'"', b'{', 0x80, 0xFF].map(|value| {
                let mut bytes = message.to_vec();
                bytes[at] = value;
                bytes
            }));
        }
    }
    let mut client = Client::start();
    let Client { mut write, .. } = client;
    let feed = tokio::spawn(async move {
        for line in lines {
            write.write_all(&line).await.unwrap();
            write.write_all(b"\n").await.unwrap();
        }
        write.write_all(b"{\"jsonrpc\":\"2.0\",\"id\":\"last\",\"method\":\"ping\"}\n").await.unwrap();
        write
    });
    let mut refused = 0;
    loop {
        let line = tokio::time::timeout(Duration::from_secs(30), client.lines.next_line()).await;
        let reply: Value = serde_json::from_str(&line.expect("an answer").unwrap().expect("open")).unwrap();
        assert_eq!(reply["jsonrpc"], "2.0", "{reply}");
        refused += usize::from(reply["error"]["code"] == McpError::PARSE_ERROR);
        if reply["id"] == "last" {
            break;
        }
    }
    assert!(refused > 500, "most corrupted lines are parse errors: {refused}");
    feed.await.unwrap();
}
