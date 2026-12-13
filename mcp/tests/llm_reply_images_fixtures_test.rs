//! Walk the reply-picture corpus (`common/fixtures/llm/replyImages/`, `llm-providers.md` §6.6),
//! one case per fixture: mcp's real client over a capturing transport for its three wires, and
//! the pure extraction for the anthropic wire, which mcp reads only through the server; the
//! byte-cap payloads are generated from each case's `payloads`.
use std::sync::Mutex;

use serde_json::{json, Value};
use stencil_mcp::llm::{chat_reply, reply_images, ChatError, ImageAttachment};

mod common;
use common::walk::Walk;
use common::wire::{config_for, load_array, messages_for, with_payloads, MockTransport};

const CASES: &str =
    concat!(env!("CARGO_MANIFEST_DIR"), "/../common/fixtures/llm/replyImages/cases.json");

fn as_json(images: &[ImageAttachment]) -> Value {
    images.iter().map(|i| json!({ "mediaType": i.media_type, "data": i.data })).collect()
}

fn expected(case: &Value) -> (Value, usize) {
    let images = if case["expectImages"].is_null() { json!([]) } else { case["expectImages"].clone() };
    (images, case["expectDropped"].as_u64().unwrap_or(0) as usize)
}

fn check_case(case: &Value) {
    let name = case["name"].as_str().expect("case name");
    let (want_images, want_dropped) = expected(case);
    if case["provider"] == "anthropic" {
        let (images, dropped) = reply_images("anthropic", &case["response"]);
        assert_eq!(as_json(&images), want_images, "[{name}] images");
        assert_eq!(dropped, want_dropped, "[{name}] dropped");
        return;
    }
    let canned = Ok(serde_json::to_string(&case["response"]).unwrap());
    let mock = MockTransport { canned, seen: Mutex::new(None) };
    let outcome = chat_reply(&mock, &config_for(case), &messages_for(case), "");
    match case["expectError"]["kind"].as_str() {
        None => {
            let reply = outcome.unwrap_or_else(|e| panic!("[{name}] chat failed: {e}"));
            assert_eq!(reply.text, case["expectReply"].as_str().unwrap(), "[{name}] reply");
            assert_eq!(as_json(&reply.images), want_images, "[{name}] images");
            assert_eq!(reply.dropped, want_dropped, "[{name}] dropped");
        }
        Some("badReply") => {
            assert!(matches!(outcome, Err(ChatError::BadReply(_))), "[{name}] got {outcome:?}");
        }
        Some(other) => panic!("[{name}] unhandled error kind {other}"),
    }
}

fn main() {
    let cases = load_array(CASES);
    let mut walk = Walk::new();
    for case in cases.iter().map(with_payloads) {
        let name = case["name"].as_str().expect("case name").to_string();
        walk.case(format!("replyImages/{name}"), move || check_case(&case));
    }
    walk.run()
}
