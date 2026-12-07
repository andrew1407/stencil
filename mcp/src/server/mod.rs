//! The MCP surface: `StencilServer`, the [`wire`] session it answers, and the tool table in
//! [`router`]. Each tool's work is a free function in [`tools`], and every call runs inside
//! the wrapper in [`call`].

mod call;
mod catalog;
mod handler;
mod roots;
mod router;
mod tools;
pub mod wire;

pub use tools::prompt::{execute_plan, run_prompt, PromptResult};

use serde_json::Value;

use crate::config::Config;
use wire::{CallToolResult, McpError, RequestContext, Tool};

/// This surface's user-facing prose, embedded from the committed canonical asset.
static PROSE: std::sync::LazyLock<serde_json::Value> = std::sync::LazyLock::new(|| {
    serde_json::from_str(include_str!("../../toolDescriptions.json"))
        .expect("mcp/toolDescriptions.json is not valid JSON")
});

/// The Stencil MCP server; its only state is the resolved configuration.
#[derive(Clone, Default)]
pub struct StencilServer {
    config: Config,
}

impl StencilServer {
    pub fn new(config: Config) -> Self {
        Self { config }
    }

    /// Every tool, as `tools/list` reports it.
    pub fn list_tools(&self) -> &'static [Tool] {
        router::tools()
    }

    /// One `tools/call`: an unknown tool is a JSON-RPC error, arguments that do not fit the
    /// tool's input a tool error, and the call itself runs under [`call::decorate`].
    pub async fn call_tool(
        &self,
        name: &str,
        arguments: Value,
        context: RequestContext,
    ) -> Result<CallToolResult, McpError> {
        router::find(name)?;
        call::decorate(context, &self.config.roots, |roots| {
            router::call(self, roots, name, arguments)
        })
        .await
    }
}

#[cfg(test)]
pub(super) mod testwire;
