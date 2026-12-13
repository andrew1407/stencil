//! `StencilServer` as the session's [`Handler`]: identity and capabilities, every tool call
//! through [`StencilServer::call_tool`], and the resources and prompts of [`super::catalog`].

use serde_json::{json, Value};

use super::wire::{Handler, McpError, RequestContext};
use super::{catalog, StencilServer, PROSE};

impl Handler for StencilServer {
    fn info(&self) -> Value {
        let instructions = PROSE["instructions"]
            .as_str()
            .expect("toolDescriptions.json: \"instructions\" must be a string");
        json!({
            "capabilities": { "prompts": {}, "resources": {}, "tools": {} },
            "serverInfo": { "name": env!("CARGO_PKG_NAME"), "version": env!("CARGO_PKG_VERSION") },
            "instructions": instructions,
        })
    }

    async fn handle(
        &self,
        method: &str,
        mut params: Value,
        context: RequestContext,
    ) -> Result<Value, McpError> {
        let arguments = params.get_mut("arguments").map(Value::take);
        let text = |key: &str| params.get(key).and_then(Value::as_str);
        let result = match method {
            "tools/list" => json!({ "tools": self.list_tools() }),
            "tools/call" => {
                let name = text("name").ok_or_else(|| McpError::invalid_params("no tool name"))?;
                to_value(self.call_tool(name, arguments.unwrap_or(Value::Null), context).await?)?
            }
            "resources/list" => json!({ "resources": catalog::resources() }),
            "resources/templates/list" => json!({ "resourceTemplates": [] }),
            "resources/read" => {
                catalog::read(text("uri").ok_or_else(|| McpError::invalid_params("no uri"))?)?
            }
            "prompts/list" => json!({ "prompts": catalog::prompts() }),
            "prompts/get" => {
                let name = text("name").ok_or_else(|| McpError::invalid_params("no prompt name"))?;
                catalog::prompt(name, arguments.as_ref())?
            }
            _ => return Err(McpError::method_not_found(method)),
        };
        Ok(result)
    }
}

fn to_value(result: impl serde::Serialize) -> Result<Value, McpError> {
    serde_json::to_value(result).map_err(|e| McpError::internal_error(e.to_string()))
}
