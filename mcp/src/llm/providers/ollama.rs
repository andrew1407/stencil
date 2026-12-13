//! §6.1 — native Ollama chat (`POST {baseUrl}/api/chat`).

use serde::Serialize;
use serde_json::Value;

use super::{to_json, ChatBody, ChatError, ChatMessage, LlmConfig, ProviderMapping, Request};
use crate::llm::Provider;
use crate::llmtransport::{clip, SNIPPET_LEN};

#[derive(Serialize)]
struct OllamaMessage<'a> {
    role: &'a str,
    content: &'a str,
    #[serde(skip_serializing_if = "Option::is_none")]
    images: Option<Vec<&'a str>>,
}

pub(super) struct Ollama;

impl ProviderMapping for Ollama {
    fn request(&self, config: &LlmConfig, system: &str, messages: &[ChatMessage]) -> Request {
        let mut wire = vec![OllamaMessage {
            role: "system",
            content: system,
            images: None,
        }];
        wire.extend(messages.iter().map(|m| OllamaMessage {
            role: m.role.as_str(),
            content: &m.text,
            images: (!m.images.is_empty())
                .then(|| m.images.iter().map(|i| i.data.as_str()).collect()),
        }));
        let body = ChatBody {
            model: &config.model,
            stream: false,
            messages: wire,
        };
        (
            format!("{}{}", config.base_url, Provider::Ollama.chat_path()),
            Vec::new(),
            to_json(&body),
        )
    }

    fn wire(&self) -> &'static str {
        "ollama"
    }

    /// Reply text = `message.content`; `done_reason: "length"` is a truncation, never a reply.
    fn reply(&self, value: &Value, raw: &str, _pictured: bool) -> Result<String, ChatError> {
        if value["done_reason"] == "length" {
            return Err(ChatError::Truncated);
        }
        value["message"]["content"]
            .as_str()
            .map(str::to_string)
            .ok_or_else(|| {
                ChatError::BadReply(format!(
                    "no message.content string in the ollama response: {}",
                    clip(raw, SNIPPET_LEN)
                ))
            })
    }
}
