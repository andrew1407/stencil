//! One stdio session: newline-delimited JSON-RPC 2.0 in, one writer out. `initialize` and
//! `ping` are answered in line; every other request runs as its own task under a cancel flag
//! that `notifications/cancelled` sets, and the client's answers reach the requests of ours.

use std::collections::HashMap;
use std::future::Future;
use std::panic::AssertUnwindSafe;
use std::pin::Pin;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll};
use std::time::Duration;

use serde_json::{json, Value};
use tokio::io::{AsyncBufReadExt, AsyncRead, AsyncWrite, AsyncWriteExt, BufReader};
use tokio::task::JoinSet;

use super::cancel::CancelToken;
use super::model::McpError;
use super::peer::{Peer, RequestContext};
use super::Handler;

/// The revisions this server speaks; a client asking for another is answered with `LATEST`.
pub const KNOWN_VERSIONS: [&str; 5] =
    ["2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25", "2026-07-28"];
pub const LATEST: &str = "2025-11-25";

/// How long the session's end waits for cancelled calls to answer and the writer to flush.
const GRACE: Duration = Duration::from_secs(2);

/// The cancel flag of every request still running, keyed by its id's JSON text.
type InFlight = Arc<Mutex<HashMap<String, CancelToken>>>;

/// Serve `handler` until `input` ends; then cancel what still runs and flush what was queued.
pub async fn serve<H, R, W>(handler: Arc<H>, input: R, mut output: W) -> std::io::Result<()>
where
    H: Handler,
    R: AsyncRead + Unpin,
    W: AsyncWrite + Unpin + Send + 'static,
{
    let (peer, mut lines) = Peer::new();
    let writer = tokio::spawn(async move {
        while let Some(line) = lines.recv().await {
            output.write_all(line.as_bytes()).await?;
            output.write_all(b"\n").await?;
            output.flush().await?;
        }
        Ok::<(), std::io::Error>(())
    });
    let mut session = Session { handler, peer, in_flight: Arc::default(), tasks: JoinSet::new() };
    let mut input = BufReader::new(input).lines();
    loop {
        tokio::select! {
            Some(_) = session.tasks.join_next(), if !session.tasks.is_empty() => {}
            line = input.next_line() => match line? {
                Some(line) if line.trim().is_empty() => {}
                Some(line) => session.receive(&line),
                None => break,
            },
        }
    }
    session.end().await;
    match tokio::time::timeout(GRACE, writer).await {
        Ok(Ok(written)) => written,
        _ => Ok(()),
    }
}

/// What the reader loop owns: the handler, the client, and the requests still running.
struct Session<H> {
    handler: Arc<H>,
    peer: Peer,
    in_flight: InFlight,
    tasks: JoinSet<()>,
}

impl<H: Handler> Session<H> {
    fn receive(&mut self, line: &str) {
        let Ok(message) = serde_json::from_str::<Value>(line) else {
            let error = McpError::new(McpError::PARSE_ERROR, "Parse error");
            return self.peer.send(&reply(&Value::Null, Err(error)));
        };
        let id = message.get("id").cloned();
        let Some(method) = message.get("method").and_then(Value::as_str) else {
            let is_answer = message.get("result").is_some() || message.get("error").is_some();
            match id.filter(|_| is_answer) {
                Some(id) => self.peer.answer(&id, answer_of(&message)),
                None => {
                    let error = McpError::new(McpError::INVALID_REQUEST, "Invalid Request");
                    self.peer.send(&reply(&Value::Null, Err(error)));
                }
            }
            return;
        };
        let params = message.get("params").cloned().unwrap_or(Value::Null);
        match (id, method) {
            (None, "notifications/cancelled") => self.cancel(&params),
            (None, _) => {}
            (Some(id), "initialize") => {
                let result = initialize(self.handler.as_ref(), &self.peer, &params);
                self.peer.send(&reply(&id, Ok(result)));
            }
            (Some(id), "ping") => self.peer.send(&reply(&id, Ok(json!({})))),
            (Some(id), _) => self.spawn(id, method.to_string(), params),
        }
    }

    fn cancel(&self, params: &Value) {
        let key = params.get("requestId").map(Value::to_string).unwrap_or_default();
        if let Some(token) = self.in_flight.lock().unwrap().get(&key) {
            token.cancel();
        }
    }

    fn spawn(&mut self, id: Value, method: String, params: Value) {
        let key = id.to_string();
        let ct = CancelToken::default();
        self.in_flight.lock().unwrap().insert(key.clone(), ct.clone());
        let progress_token = params.pointer("/_meta/progressToken").cloned();
        let cancelled = ct.clone();
        let context = RequestContext { peer: self.peer.clone(), ct, progress_token };
        let (handler, peer) = (self.handler.clone(), self.peer.clone());
        let untrack = Untrack(self.in_flight.clone(), key);
        self.tasks.spawn(async move {
            let call = Box::pin(async move { handler.handle(&method, params, context).await });
            let outcome = Contained(call).await;
            drop(untrack);
            let outcome = outcome.unwrap_or_else(|| Err(McpError::internal_error("the call failed")));
            // A request the client cancelled is not answered.
            if !cancelled.is_cancelled() {
                peer.send(&reply(&id, outcome));
            }
        });
    }

    /// Cancel every running request, give them the grace to finish, abort the rest.
    async fn end(mut self) {
        for token in self.in_flight.lock().unwrap().values() {
            token.cancel();
        }
        let tasks = &mut self.tasks;
        let _ = tokio::time::timeout(GRACE, async { while tasks.join_next().await.is_some() {} }).await;
        self.tasks.shutdown().await;
    }
}

/// A call's future with its panic caught: a panicking call fails alone, never the session.
struct Contained<T>(Pin<Box<dyn Future<Output = T> + Send>>);

impl<T> Future for Contained<T> {
    type Output = Option<T>;

    fn poll(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Option<T>> {
        match std::panic::catch_unwind(AssertUnwindSafe(|| self.0.as_mut().poll(cx))) {
            Ok(Poll::Ready(value)) => Poll::Ready(Some(value)),
            Ok(Poll::Pending) => Poll::Pending,
            Err(_) => Poll::Ready(None),
        }
    }
}

/// Drops a request's cancel flag from the in-flight map however its task ends.
struct Untrack(InFlight, String);

impl Drop for Untrack {
    fn drop(&mut self) {
        self.0.lock().unwrap().remove(&self.1);
    }
}

fn initialize<H: Handler>(handler: &H, peer: &Peer, params: &Value) -> Value {
    peer.set_capabilities(params.get("capabilities").cloned().unwrap_or_else(|| json!({})));
    let asked = params.get("protocolVersion").and_then(Value::as_str).unwrap_or_default();
    let version = KNOWN_VERSIONS.into_iter().find(|known| *known == asked).unwrap_or(LATEST);
    let mut result = handler.info();
    result["protocolVersion"] = json!(version);
    result
}

fn answer_of(message: &Value) -> Result<Value, McpError> {
    match message.get("error") {
        Some(error) => {
            let code = error["code"].as_i64().unwrap_or(0) as i32;
            Err(McpError::new(code, error["message"].as_str().unwrap_or_default()))
        }
        None => Ok(message["result"].clone()),
    }
}

fn reply(id: &Value, outcome: Result<Value, McpError>) -> Value {
    match outcome {
        Ok(result) => json!({ "jsonrpc": "2.0", "id": id, "result": result }),
        Err(error) => json!({ "jsonrpc": "2.0", "id": id, "error": error }),
    }
}
