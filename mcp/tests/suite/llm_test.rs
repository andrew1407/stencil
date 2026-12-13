//! Provider config resolution (§5). Each provider's wire shape (§6.1–§6.3) is walked from the
//! shared corpus by `tests/llm_wire_fixtures_test.rs`.

use crate::common;
use common::llm::{env, provider_env};

use stencil_mcp::config::LlmEnv;
use stencil_mcp::llm::{LlmConfig, Provider};

#[test]
fn provider_defaults_follow_the_contract_table() {
    let config = LlmConfig::resolve(&env(), None).unwrap();
    assert_eq!(config.provider, Provider::Ollama);
    assert_eq!(config.base_url, "http://localhost:11434");
    assert_eq!(config.model, "");

    let config = LlmConfig::resolve(&provider_env("openai-compat"), None).unwrap();
    assert_eq!(config.base_url, "http://localhost:1234/v1");
}

#[test]
fn overrides_beat_env_which_beats_defaults() {
    let env = LlmEnv {
        provider: Some("openai-compat".into()),
        base_url: Some("http://box:9000/v1".into()),
        model: Some("envmodel".into()),
        api_key: Some("k".into()),
        ..LlmEnv::default()
    };
    let config = LlmConfig::resolve(&env, None).unwrap();
    assert_eq!(config.provider, Provider::OpenaiCompat);
    assert_eq!(config.base_url, "http://box:9000/v1");
    assert_eq!(config.model, "envmodel");

    // `model` is the ONLY per-call override; the provider and endpoint stay as the
    // operator configured them, so a caller cannot redirect the API key.
    let config = LlmConfig::resolve(&env, Some("m2")).unwrap();
    assert_eq!(config.provider, Provider::OpenaiCompat);
    assert_eq!(config.base_url, "http://box:9000/v1");
    assert_eq!(config.model, "m2");
    assert_eq!(config.api_key, "k");
}

#[test]
fn a_trailing_slash_on_the_env_base_url_is_trimmed() {
    let env = LlmEnv {
        provider: Some("ollama".into()),
        base_url: Some("http://other:1/".into()),
        ..LlmEnv::default()
    };
    let config = LlmConfig::resolve(&env, None).unwrap();
    assert_eq!(config.base_url, "http://other:1");
}

#[test]
fn unknown_provider_and_missing_server_url_error() {
    let err = LlmConfig::resolve(&provider_env("anthropic"), None).unwrap_err();
    assert!(err.contains("unknown LLM provider"), "{err}");

    let err = LlmConfig::resolve(&provider_env("stencil-server"), None).unwrap_err();
    assert!(err.contains("STENCIL_LLM_SERVER_URL"), "{err}");
}
