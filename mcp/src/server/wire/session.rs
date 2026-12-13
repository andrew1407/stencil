//! One stdio session: newline-delimited JSON-RPC 2.0 in, one writer out. `initialize` and
//! `ping` are answered in line; every other request runs as its own task under a cancel flag
//! that `notifications/cancelled` sets, and the client's answers reach the requests of ours.

use std::collections::hash_map::{Entry, HashMap};
use std::future::Future;
use std::panic::AssertUnwindSafe;
use std::pin::Pin;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll};
use std::time::Duration;

use serde_json::{json, Value};
use tokio::io::{AsyncRead, AsyncWrite, AsyncWriteExt};
use tokio::task::JoinSet;

use super::cancel::CancelToken;
use super::lines::{Line, LineReader, MAX_LINE_BYTES};
use super::model::McpError;
use super::peer::{Peer, RequestContext};
use super::Handler;

/// The revisions this server speaks; a client asking for another is answered with `LATEST`.
pub const KNOWN_VERSIONS: [&str; 4] = ["2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25"];
pub const LATEST: &str = "2025-11-25";

/// How long the session's end lets running calls finish and answer, and the writer flush.
const GRACE: Duration = Duration::from_secs(2);

/// The cancel flag of every request still running, keyed by its id's JSON text.
type InFlight = Arc<Mutex<HashMap<String, CancelToken>>>;

/// Serve `handler` until `input` ends; then answer what finishes within the grace, cancel the
/// rest and flush what was queued.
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
    let mut input = LineReader::new(input, MAX_LINE_BYTES);
    loop {
        tokio::select! {
            Some(_) = session.tasks.join_next(), if !session.tasks.is_empty() => {}
            line = input.next() => match line? {
                Some(Line::Bytes(line)) if line.trim_ascii().is_empty() => {}
                Some(Line::Bytes(line)) => session.receive(&line),
                Some(Line::TooLong) => session.refuse(McpError::INVALID_REQUEST, "message too long"),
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
    /// A message that names no request to answer is refused under the null id.
    fn refuse(&self, code: i32, message: &str) {
        self.peer.send(&reply(&Value::Null, Err(McpError::new(code, message))));
    }

    fn receive(&mut self, line: &[u8]) {
        let Ok(mut message) = serde_json::from_slice::<Value>(line) else {
            return self.refuse(McpError::PARSE_ERROR, "Parse error");
        };
        let id = message.get("id").cloned();
        let Some(method) = message.get("method").and_then(Value::as_str).map(str::to_owned) else {
            let is_answer = message.get("result").is_some() || message.get("error").is_some();
            match id.filter(|_| is_answer) {
                Some(id) => self.peer.answer(&id, answer_of(&message)),
                None => self.refuse(McpError::INVALID_REQUEST, "Invalid Request"),
            }
            return;
        };
        let params = message.get_mut("params").map(Value::take).unwrap_or(Value::Null);
        match (id, method.as_str()) {
            (None, "notifications/cancelled") => self.cancel(&params),
            (None, _) => {}
            (Some(id), "initialize") => {
                let result = initialize(self.handler.as_ref(), &self.peer, &params);
                self.peer.send(&reply(&id, Ok(result)));
            }
            (Some(id), "ping") => self.peer.send(&reply(&id, Ok(json!({})))),
            (Some(id), _) => self.spawn(id, method, params),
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
        // One cancel flag per id: a second request under a running id would take the first's.
        if let Entry::Vacant(free) = self.in_flight.lock().unwrap().entry(key.clone()) {
            free.insert(ct.clone());
        } else {
            let error = McpError::new(McpError::INVALID_REQUEST, "request id is already in use");
            return self.peer.send(&reply(&id, Err(error)));
        }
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

    /// Give every running request the grace to finish and be answered; cancel and abort the rest,
    /// which are never answered.
    async fn end(mut self) {
        let tasks = &mut self.tasks;
        let _ = tokio::time::timeout(GRACE, async { while tasks.join_next().await.is_some() {} }).await;
        for token in self.in_flight.lock().unwrap().values() {
            token.cancel();
        }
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
