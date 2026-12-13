//! What the shared wire corpus (`tests/llm_wire_fixtures_test.rs`) has no vector for: a
//! stencil-server with no token, and a 200 body that is not the provider's reply at all.

use crate::common;
use common::llm::{env, user_message, MockTransport};

use stencil_mcp::config::LlmEnv;
use stencil_mcp::llm::{chat, ChatError, LlmConfig};

#[test]
fn stencil_server_without_a_token_sends_no_auth_header() {
    let transport = MockTransport::new(r#"{"text":"ok","stopReason":"end_turn"}"#);
    let env = LlmEnv {
        provider: Some("stencil-server".into()),
        server_url: Some("http://stencil.example.com:8090".into()),
        ..LlmEnv::default()
    };
    let config = LlmConfig::resolve(&env, None).unwrap();
    chat(&transport, &config, &user_message("hi", vec![]), "").unwrap();
    let (url, headers, _) = transport.single_call();
    assert_eq!(url, "http://stencil.example.com:8090/llm/chat");
    assert!(headers.is_empty());
}

// ── Malformed provider responses ──

#[test]
fn missing_reply_fields_are_bad_reply_errors() {
    let config = LlmConfig::resolve(&env(), None).unwrap();
    let transport = MockTransport::new(r#"{"unexpected":true}"#);
    let err = chat(&transport, &config, &user_message("hi", vec![]), "").unwrap_err();
    assert!(matches!(err, ChatError::BadReply(_)), "{err}");

    let transport = MockTransport::new("not json at all");
    let err = chat(&transport, &config, &user_message("hi", vec![]), "").unwrap_err();
    assert!(matches!(err, ChatError::BadReply(_)), "{err}");
}
