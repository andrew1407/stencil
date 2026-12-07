//! The `tools/call` harness: a server and a detached request context, so a test can drive
//! the public `StencilServer::call_tool` the way the session does. The context's peer offers
//! nothing and its lines go nowhere — nothing here ever calls back to a client.

use serde_json::Value;
use stencil_mcp::config::Config;
use stencil_mcp::confine::Roots;
use stencil_mcp::server::wire::{CallToolResult, McpError, RequestContext};
use stencil_mcp::server::StencilServer;

pub struct Harness {
    pub server: StencilServer,
}

impl Harness {
    pub fn new() -> Harness {
        Harness::with_config(Config::default())
    }

    /// A server whose operator roots are `dir` — the client here offers none of its own.
    pub fn rooted(dir: &std::path::Path) -> Harness {
        let roots = Roots::new([dir.to_path_buf()]).expect("a root");
        Harness::with_config(Config { roots, ..Config::default() })
    }

    pub fn with_config(config: Config) -> Harness {
        Harness { server: StencilServer::new(config) }
    }

    pub fn context(&self) -> RequestContext {
        RequestContext::detached()
    }

    pub async fn call(&self, name: &str, arguments: Value) -> Result<CallToolResult, McpError> {
        self.server.call_tool(name, arguments, self.context()).await
    }
}

/// The JSON an MCP client would see for a tool result.
pub fn wire(result: &CallToolResult) -> Value {
    serde_json::to_value(result).expect("a tool result serializes")
}

/// The text of a tool result's first content block.
pub fn text_of(result: &CallToolResult) -> String {
    wire(result)["content"][0]["text"].as_str().expect("a text block").to_string()
}

/// The structured payload: the second block, whose text is serialized JSON.
pub fn payload_of(result: &CallToolResult) -> Value {
    let wire = wire(result);
    let raw = wire["content"][1]["text"].as_str().expect("a JSON payload block");
    serde_json::from_str(raw).expect("the payload block holds valid JSON")
}
