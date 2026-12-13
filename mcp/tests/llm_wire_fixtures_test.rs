//! Walk the shared LLM wire fixtures (`common/fixtures/llm/providerWire/`)
//! through mcp's real client against a capturing mock transport, one case per fixture.
//!
//! mcp sends its own §4 canonical prompt, so the walker asserts that first and then
//! substitutes the fixture's system text before the deep compare.
use std::sync::{LazyLock, Mutex};

use serde_json::Value;
use stencil_mcp::llm::{chat, llm_system_prompt, ChatError, LlmConfig};
use stencil_mcp::llmtransport::LlmError;

mod common;
use common::walk::Walk;
use common::wire::{config_for, env_for, load_array, messages_for, system_slot, MockTransport};

const WIRE_DIR: &str =
    concat!(env!("CARGO_MANIFEST_DIR"), "/../common/fixtures/llm/providerWire");

const WIRE_FILES: [&str; 4] = ["ollama.json", "openai.json", "server.json", "httpErrors.json"];

static CORPUS: LazyLock<Vec<(&'static str, Vec<Value>)>> = LazyLock::new(|| {
    WIRE_FILES.iter().map(|f| (*f, load_array(&format!("{WIRE_DIR}/{f}")))).collect()
});

fn check_case(case: &Value) {
    let name = case["name"].as_str().expect("case name");
    let ov = &common::overrides("providerWire")[name];
    // An endpoint the settings never resolved: mcp refuses the configuration, so nothing is sent.
    if case["expectError"]["kind"] == "config" {
        assert!(case["expectNoRequest"] == true, "[{name}] a config error sends nothing");
        let refused = LlmConfig::resolve(&env_for(case), None).expect_err("settings must be refused");
        assert!(refused.contains("STENCIL_LLM_SERVER_URL"), "[{name}] {refused}");
        return;
    }
    let config = config_for(case);
    let messages = messages_for(case);

    let canned = if !case["response"].is_null() {
        Ok(serde_json::to_string(&case["response"]).unwrap())
    } else {
        let er = &case["errorResponse"];
        let status = u16::try_from(er["status"].as_u64().unwrap()).unwrap();
        let body = match &er["body"] {
            Value::String(s) => s.clone(),
            other => serde_json::to_string(other).unwrap(),
        };
        Err((status, body))
    };
    let mock = MockTransport { canned, seen: Mutex::new(None) };

    let outcome = chat(&mock, &config, &messages, "");

    // The request: URL, Authorization presence/value, and the exact JSON body.
    let seen = mock.seen.lock().unwrap();
    let seen = seen.as_ref().unwrap_or_else(|| panic!("[{name}] no request captured"));
    assert_eq!(seen.url, case["expectUrl"].as_str().unwrap(), "[{name}] url");
    let auth = seen
        .headers
        .iter()
        .find(|(k, _)| k.eq_ignore_ascii_case("authorization"))
        .map(|(_, v)| v.as_str());
    assert_eq!(auth, case["expectAuthorization"].as_str(), "[{name}] Authorization header");
    let others = seen.headers.len() - usize::from(auth.is_some());
    assert_eq!(others, 0, "[{name}] a header beside Authorization: {:?}", seen.headers);

    let mut body: Value = serde_json::from_str(&seen.body).unwrap();
    let slot = system_slot(config.provider, &mut body);
    assert_eq!(
        slot.as_str(),
        Some(llm_system_prompt()),
        "[{name}] mcp always sends its own canonical §4 prompt"
    );
    // Substitute the fixture's stand-in system text, then compare the WHOLE body.
    *slot = case["chat"]["system"].clone();
    assert_eq!(body, case["expectBody"], "[{name}] request body");

    // The trait's one verb is a JSON POST (PlainHttpTransport writes the method and Content-Type).
    assert!(seen.body.starts_with('{'), "[{name}] a JSON body");

    // The configured key (8+ characters) appears in no error text, whatever mcp's own wording.
    let key = config.api_key.as_str();
    if let Err(e) = &outcome {
        assert!(key.chars().count() < 8 || !e.to_string().contains(key), "[{name}] the key leaked: {e}");
    }

    // The outcome: reply or typed error; override.kind pins mcp-side divergences.
    let want_kind = ov["kind"].as_str().or(case["expectError"]["kind"].as_str());
    match want_kind {
        None => {
            let reply = outcome.unwrap_or_else(|e| panic!("[{name}] chat failed: {e}"));
            assert_eq!(reply, case["expectReply"].as_str().unwrap(), "[{name}] reply");
        }
        Some("badReply") => {
            assert!(
                matches!(outcome, Err(ChatError::BadReply(_))),
                "[{name}] pinned as BadReply, got {outcome:?}"
            );
        }
        Some("disabled") => {
            let Err(ChatError::Disabled(reason)) = outcome else {
                panic!("[{name}] expected the typed disabled error, got {outcome:?}");
            };
            assert_eq!(reason, case["expectError"]["message"].as_str().unwrap(), "[{name}]");
        }
        Some("truncated") => {
            assert!(
                matches!(outcome, Err(ChatError::Truncated)),
                "[{name}] expected the typed truncation error, got {outcome:?}"
            );
            assert!(ChatError::Truncated.to_string().contains("truncated"), "[{name}] wording");
        }
        Some("refusal") => {
            let Err(ChatError::Refusal(text)) = outcome else {
                panic!("[{name}] expected a refusal error, got {outcome:?}");
            };
            assert_eq!(text, case["expectError"]["message"].as_str().unwrap(), "[{name}]");
        }
        Some("http") => {
            let Err(ChatError::Transport(err)) = outcome else {
                panic!("[{name}] expected an http-status error, got {outcome:?}");
            };
            let LlmError::Status { status, .. } = &err else {
                panic!("[{name}] expected LlmError::Status, got {err:?}");
            };
            let want_status =
                u16::try_from(case["expectError"]["status"].as_u64().unwrap()).unwrap();
            assert_eq!(*status, want_status, "[{name}] status");
            // message: mcp's own sanitizer/fallback text where it diverges (override).
            let want_message = ov["message"]
                .as_str()
                .or(case["expectError"]["message"].as_str())
                .unwrap();
            assert_eq!(err.to_string(), want_message, "[{name}] message");
        }
        Some(other) => panic!("[{name}] unhandled error kind {other}"),
    }
}

fn main() {
    let mut walk = Walk::new();
    for (file, cases) in &*CORPUS {
        let family = file.trim_end_matches(".json");
        for case in cases {
            let name = case["name"].as_str().expect("case name");
            walk.case(format!("{family}/{name}"), || check_case(case));
        }
    }
    walk.run()
}
