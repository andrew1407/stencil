//! The Model Context Protocol over stdio, hand-written: the session loop, the client peer,
//! per-request cancellation and the result shapes. It knows no tool; a [`Handler`] answers
//! every method but `initialize` and `ping`.

mod cancel;
mod lines;
mod model;
mod peer;
mod schema;
mod session;

use std::future::Future;

use serde_json::Value;

pub use cancel::CancelToken;
pub use model::{CallToolResult, Content, Hints, McpError, Tool};
pub use peer::{Peer, RequestContext};
pub use schema::{input_schema, output_schema};
pub use session::serve;

/// The server behind a session.
pub trait Handler: Send + Sync + 'static {
    /// The `initialize` result but its `protocolVersion`: capabilities, `serverInfo`, prose.
    fn info(&self) -> Value;

    /// One request's result, or the JSON-RPC error it answers with.
    fn handle(
        &self,
        method: &str,
        params: Value,
        context: RequestContext,
    ) -> impl Future<Output = Result<Value, McpError>> + Send;
}

#[cfg(test)]
mod session_tests;
