//! The one wrapper every tool call runs through: it fixes the call's roots, scopes its
//! progress reports to the client's token, and drops the call the moment the client
//! cancels it — which kills every CLI child the call started (`kill_on_drop`).

use std::future::Future;
use std::sync::Mutex;

use serde_json::json;

use super::roots;
use super::tools::err_result;
use super::wire::{CallToolResult, McpError, RequestContext};
use crate::confine::Roots;
use crate::pipeline::progress::{self, Sink};

/// Resolve the call's roots, then run `call` on them under cancellation with its progress
/// routed to the client.
pub async fn decorate<F, Fut>(
    context: RequestContext,
    fallback: &Roots,
    call: F,
) -> Result<CallToolResult, McpError>
where
    F: FnOnce(Roots) -> Fut,
    Fut: Future<Output = Result<CallToolResult, McpError>>,
{
    let roots = roots::resolve(&context.peer, fallback).await;
    let sink = progress_sink(&context);
    tokio::select! {
        biased;
        _ = context.ct.cancelled() => Ok(err_result("the call was cancelled by the client".into())),
        result = progress::scope(sink, call(roots)) => result,
    }
}

/// A sink sending each report as a numbered `notifications/progress`, when the request carried
/// a progress token. Reports share the session's one queue with the result, so every one
/// reaches the client before it.
fn progress_sink(context: &RequestContext) -> Option<Sink> {
    let token = context.progress_token.clone()?;
    let peer = context.peer.clone();
    // Numbered and queued under one lock, so concurrent reports still arrive in step order.
    let step = Mutex::new(0u64);
    Some(Sink::new(move |message| {
        let mut step = step.lock().unwrap();
        *step += 1;
        let params = json!({ "progressToken": token, "progress": *step as f64, "message": message });
        peer.notify("notifications/progress", params);
    }))
}
