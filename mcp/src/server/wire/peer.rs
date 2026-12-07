//! The client as the server sees it: the one outgoing line queue every response, notification
//! and server-to-client request goes through, the capabilities the client offered at
//! `initialize`, and the requests of ours still awaiting its answer.

use std::collections::HashMap;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex, OnceLock};

use serde_json::{json, Value};
use tokio::sync::{mpsc, oneshot};

use super::cancel::CancelToken;
use super::model::McpError;

type Pending = Mutex<HashMap<u64, oneshot::Sender<Result<Value, McpError>>>>;

#[derive(Clone)]
pub struct Peer(Arc<Shared>);

struct Shared {
    outgoing: mpsc::UnboundedSender<String>,
    capabilities: OnceLock<Value>,
    pending: Pending,
    next_id: AtomicU64,
}

impl Peer {
    /// A peer and the receiving end of its line queue, which the session's writer drains.
    pub fn new() -> (Peer, mpsc::UnboundedReceiver<String>) {
        let (outgoing, lines) = mpsc::unbounded_channel();
        let shared = Shared {
            outgoing,
            capabilities: OnceLock::new(),
            pending: Mutex::new(HashMap::new()),
            next_id: AtomicU64::new(1),
        };
        (Peer(Arc::new(shared)), lines)
    }

    /// One JSON-RPC message queued as one line; a closed session drops it.
    pub fn send(&self, message: &Value) {
        let _ = self.0.outgoing.send(message.to_string());
    }

    pub fn notify(&self, method: &str, params: Value) {
        self.send(&json!({ "jsonrpc": "2.0", "method": method, "params": params }));
    }

    pub(super) fn set_capabilities(&self, capabilities: Value) {
        let _ = self.0.capabilities.set(capabilities);
    }

    /// Whether the client's `initialize` offered `capability` (`roots`, `sampling`, …).
    pub fn offers(&self, capability: &str) -> bool {
        self.0.capabilities.get().is_some_and(|c| c.get(capability).is_some_and(|v| !v.is_null()))
    }

    /// A server-to-client request and its result. Dropping the future forgets the request,
    /// so an answer that comes later is discarded.
    pub async fn request(&self, method: &str, params: Value) -> Result<Value, McpError> {
        let id = self.0.next_id.fetch_add(1, Ordering::Relaxed);
        let (answer, answered) = oneshot::channel();
        self.0.pending.lock().unwrap().insert(id, answer);
        let _forget = Forget { peer: self, id };
        self.send(&json!({ "jsonrpc": "2.0", "id": id, "method": method, "params": params }));
        answered.await.unwrap_or_else(|_| Err(McpError::internal_error("the session closed")))
    }

    /// Route the client's answer to the request of ours it names; any other id is dropped.
    pub(super) fn answer(&self, id: &Value, outcome: Result<Value, McpError>) {
        let Some(id) = id.as_u64() else { return };
        if let Some(waiting) = self.0.pending.lock().unwrap().remove(&id) {
            let _ = waiting.send(outcome);
        }
    }

    #[cfg(test)]
    pub(super) fn pending_requests(&self) -> usize {
        self.0.pending.lock().unwrap().len()
    }
}

/// Removes a request from the pending map on every way out of [`Peer::request`].
struct Forget<'a> {
    peer: &'a Peer,
    id: u64,
}

impl Drop for Forget<'_> {
    fn drop(&mut self) {
        self.peer.0.pending.lock().unwrap().remove(&self.id);
    }
}

/// What one client request runs with: the peer, its cancel flag and the progress token its
/// `_meta` carried.
#[derive(Clone)]
pub struct RequestContext {
    pub peer: Peer,
    pub ct: CancelToken,
    pub progress_token: Option<Value>,
}

impl RequestContext {
    /// A context over a peer whose lines go nowhere and which offers nothing — for driving a
    /// handler without a session.
    pub fn detached() -> RequestContext {
        let (peer, _) = Peer::new();
        RequestContext { peer, ct: CancelToken::default(), progress_token: None }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Duration;

    #[tokio::test]
    async fn an_answer_reaches_its_request_and_a_dropped_request_leaves_nothing_pending() {
        let (peer, mut lines) = Peer::new();
        let asking = tokio::spawn({
            let peer = peer.clone();
            async move { peer.request("roots/list", json!({})).await }
        });
        let sent: Value = serde_json::from_str(&lines.recv().await.unwrap()).unwrap();
        assert_eq!(sent["method"], "roots/list");
        peer.answer(&sent["id"], Ok(json!({ "roots": [] })));
        assert_eq!(asking.await.unwrap(), Ok(json!({ "roots": [] })));

        let timed_out = tokio::time::timeout(Duration::from_millis(20), peer.request("x", json!({})));
        assert!(timed_out.await.is_err());
        assert_eq!(peer.pending_requests(), 0, "a timed-out request is evicted");
        peer.answer(&json!(2), Ok(json!({})));
    }

    #[test]
    fn a_capability_counts_only_when_the_client_offered_it() {
        let (peer, _lines) = Peer::new();
        assert!(!peer.offers("roots"));
        peer.set_capabilities(json!({ "roots": { "listChanged": true }, "sampling": null }));
        assert!(peer.offers("roots"));
        assert!(!peer.offers("sampling") && !peer.offers("elicitation"));
    }
}
