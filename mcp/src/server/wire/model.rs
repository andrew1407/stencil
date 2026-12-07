//! The MCP result and error shapes this server sends, serialized exactly as the protocol's
//! schema spells them: a JSON-RPC error object, a `tools/call` result and its content blocks,
//! and a `tools/list` entry.

use serde::Serialize;
use serde_json::{json, Value};

/// A JSON-RPC error object; `data` is omitted when empty.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct McpError {
    pub code: i32,
    pub message: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub data: Option<Value>,
}

impl McpError {
    pub const PARSE_ERROR: i32 = -32700;
    pub const INVALID_REQUEST: i32 = -32600;
    pub const METHOD_NOT_FOUND: i32 = -32601;
    pub const INVALID_PARAMS: i32 = -32602;
    pub const INTERNAL_ERROR: i32 = -32603;
    /// MCP's own code for a `resources/read` of an unknown URI.
    pub const RESOURCE_NOT_FOUND: i32 = -32002;

    pub fn new(code: i32, message: impl Into<String>) -> McpError {
        McpError { code, message: message.into(), data: None }
    }

    pub fn invalid_params(message: impl Into<String>) -> McpError {
        McpError::new(McpError::INVALID_PARAMS, message)
    }

    pub fn internal_error(message: impl Into<String>) -> McpError {
        McpError::new(McpError::INTERNAL_ERROR, message)
    }

    pub fn resource_not_found(message: impl Into<String>) -> McpError {
        McpError::new(McpError::RESOURCE_NOT_FOUND, message)
    }

    pub fn method_not_found(method: &str) -> McpError {
        McpError::new(McpError::METHOD_NOT_FOUND, method)
    }
}

impl std::fmt::Display for McpError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}: {}", self.code, self.message)
    }
}

/// One content block of a tool result; an image's `data` is base64.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(tag = "type", rename_all = "lowercase")]
pub enum Content {
    Text {
        text: String,
    },
    Image {
        data: String,
        #[serde(rename = "mimeType")]
        mime_type: String,
    },
}

impl Content {
    pub fn text(text: impl Into<String>) -> Content {
        Content::Text { text: text.into() }
    }

    pub fn image(data: impl Into<String>, mime_type: impl Into<String>) -> Content {
        Content::Image { data: data.into(), mime_type: mime_type.into() }
    }

    /// `value` as compact JSON text.
    pub fn json(value: &impl Serialize) -> Result<Content, McpError> {
        serde_json::to_string(value)
            .map(Content::text)
            .map_err(|e| McpError::internal_error(format!("unserializable result: {e}")))
    }
}

/// A `tools/call` result: a refusal is `isError: true`, never a JSON-RPC error.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct CallToolResult {
    pub content: Vec<Content>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub structured_content: Option<Value>,
    pub is_error: bool,
}

impl CallToolResult {
    pub fn success(content: Vec<Content>) -> CallToolResult {
        CallToolResult { content, structured_content: None, is_error: false }
    }

    pub fn error(content: Vec<Content>) -> CallToolResult {
        CallToolResult { content, structured_content: None, is_error: true }
    }
}

/// A tool's behaviour hints; `destructive` is meaningful only for a tool that writes.
#[derive(Debug, Clone, Copy)]
pub struct Hints {
    pub read_only: bool,
    pub destructive: Option<bool>,
    pub open_world: bool,
}

/// One `tools/list` entry.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Tool {
    pub name: &'static str,
    pub description: &'static str,
    pub input_schema: Value,
    pub output_schema: Value,
    pub annotations: Value,
}

impl Tool {
    pub fn new(
        name: &'static str,
        description: &'static str,
        hints: Hints,
        input_schema: Value,
        output_schema: Value,
    ) -> Tool {
        let mut annotations = json!({
            "readOnlyHint": hints.read_only,
            "openWorldHint": hints.open_world,
        });
        if let Some(destructive) = hints.destructive {
            annotations["destructiveHint"] = json!(destructive);
        }
        Tool { name, description, input_schema, output_schema, annotations }
    }
}
