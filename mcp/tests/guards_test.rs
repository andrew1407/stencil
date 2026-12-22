//! The Phase-1 spawn/response guards, each proven by the thing it blocks: the per-invocation
//! CLI deadline (a hung child is killed, not abandoned) and the response-body cap.

use std::path::{Path, PathBuf};
use std::time::Duration;

use stencil_mcp::args::EditParams;
use stencil_mcp::config::cli_timeout;
use stencil_mcp::llmtransport::{LlmError, LlmTransport, PlainHttpTransport};

mod common;
use common::rest::canned;

// ── The CLI spawn deadline ──

/// `STENCIL_CLI` is process-wide, so the two tests that resolve the binary take turns —
/// otherwise the real-CLI test can pick up the sleeping stub.
static CLI_ENV: std::sync::Mutex<()> = std::sync::Mutex::new(());

fn cli_env() -> std::sync::MutexGuard<'static, ()> {
    CLI_ENV.lock().unwrap_or_else(|e| e.into_inner())
}

/// Puts the run's own value of each variable back when dropped (a failing assert included), so a
/// test that points `STENCIL_CLI` at a stub never hides the real CLI from the live tests after it.
struct EnvRestore(Vec<(&'static str, Option<std::ffi::OsString>)>);

impl EnvRestore {
    fn save(names: &[&'static str]) -> Self {
        Self(names.iter().map(|n| (*n, std::env::var_os(n))).collect())
    }
}

impl Drop for EnvRestore {
    fn drop(&mut self) {
        for (name, value) in &self.0 {
            match value {
                Some(v) => std::env::set_var(name, v),
                None => std::env::remove_var(name),
            }
        }
    }
}

/// A `/bin/sh` stub standing in for the CLI: sleep a minute, far past the deadline and every
/// bound below, then touch `marker`, which only ever appears if the child outlived the kill.
#[cfg(unix)]
fn sleeping_cli(dir: &Path, marker: &Path) -> PathBuf {
    use std::os::unix::fs::PermissionsExt;
    let path = dir.join("stencil-stub");
    let script = format!("#!/bin/sh\nsleep 60\n: > \"{}\"\n", marker.display());
    std::fs::write(&path, script).expect("write the stub");
    std::fs::set_permissions(&path, std::fs::Permissions::from_mode(0o755)).expect("chmod +x");
    path
}

#[cfg(unix)]
#[tokio::test]
async fn a_hung_cli_is_killed_at_the_deadline_and_reported_in_the_clis_error_shape() {
    let _env = cli_env();
    let _restore = EnvRestore::save(&["STENCIL_CLI", "STENCIL_CLI_TIMEOUT_SECONDS"]);
    let dir = stencil_mcp::temp::tempdir().expect("a temp dir");
    let marker = dir.path().join("survived");
    let stub = sleeping_cli(dir.path(), &marker);
    std::env::set_var("STENCIL_CLI", &stub);
    std::env::set_var("STENCIL_CLI_TIMEOUT_SECONDS", "1");

    // The deadline is read per spawn, and falls back to 120s for blank/zero/unparseable.
    assert_eq!(cli_timeout(), Duration::from_secs(1));

    let started = std::time::Instant::now();
    let argv = stencil_mcp::args::build_probe_argv("ignored.png").unwrap();
    let err = stencil_mcp::pipeline::run_probe(&argv)
        .await
        .expect_err("a CLI that never exits must not resolve");
    let elapsed = started.elapsed();

    assert!(
        err.starts_with("error:") && err.contains("timed out after 1s and was terminated"),
        "expected the CLI's own `error:` shape, got {err:?}"
    );
    assert!(elapsed < Duration::from_secs(15), "returned only after {elapsed:?}");

    // Killed, not merely abandoned: the stub's shell leaves the process table long before its sleep ends.
    assert!(common::stub::ended(&stub, Duration::from_secs(20)).await, "the timed-out CLI kept running");
    assert!(!marker.exists(), "the timed-out CLI kept running past the deadline");

    std::env::set_var("STENCIL_CLI_TIMEOUT_SECONDS", "0");
    assert_eq!(cli_timeout(), Duration::from_secs(120));
    std::env::set_var("STENCIL_CLI_TIMEOUT_SECONDS", "not-a-number");
    assert_eq!(cli_timeout(), Duration::from_secs(120));
    std::env::remove_var("STENCIL_CLI_TIMEOUT_SECONDS");
    assert_eq!(cli_timeout(), Duration::from_secs(120));
}

// ── The response-body cap ──

/// The cap matches the collaboration server's `ReplyReadCap` (40 MiB: `reply.maxBytes` plus one
/// `maxClipBytes` clip as base64); a declared `Content-Length` over it is refused unread.
#[test]
fn a_declared_body_over_40_mib_is_refused_without_being_read() {
    let (base, _) = canned(
        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 41943041\r\n\r\n",
    );
    let err = PlainHttpTransport::with_timeout(Duration::from_secs(5))
        .post_json(&base, &[], "{}")
        .expect_err("an oversize body must not be accepted");
    match &err {
        LlmError::BadResponse(message) => assert_eq!(message, "response body exceeds 40 MiB"),
        other => panic!("expected BadResponse, got {other:?}"),
    }
}

/// The guard is a ceiling, not a ban: a body of exactly the cap is read whole, and an undeclared
/// one (read to the end of the stream) is refused at its first byte past it.
#[test]
fn a_body_at_the_cap_is_accepted_and_one_byte_past_it_is_refused() {
    const CAP: usize = 40 << 20;
    let transport = PlainHttpTransport::with_timeout(Duration::from_secs(30));
    let mut at_cap = format!("HTTP/1.1 200 OK\r\nContent-Length: {CAP}\r\n\r\n").into_bytes();
    at_cap.resize(at_cap.len() + CAP, b' ');
    let body = transport.post_json(&canned(at_cap).0, &[], "{}").expect("a body at the cap");
    assert_eq!(body.len(), CAP);

    let mut past = b"HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n".to_vec();
    past.resize(past.len() + CAP + 1, b' ');
    match transport.post_json(&canned(past).0, &[], "{}") {
        Err(LlmError::BadResponse(message)) => assert_eq!(message, "response body exceeds 40 MiB"),
        other => panic!("expected BadResponse, got {:?}", other.map(|body| body.len())),
    }
}

/// A server that answers and closes at once: on macOS the read timeout can no longer be set on that
/// socket, and the reply already sent must still be read, every time.
#[test]
fn a_reply_from_a_server_that_already_closed_is_still_read() {
    for round in 0..50 {
        let (base, _) = canned("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 2\r\n\r\n{}");
        let body = PlainHttpTransport::with_timeout(Duration::from_secs(5))
            .post_json(&base, &[], "{}")
            .unwrap_or_else(|e| panic!("round {round}: {e:?}"));
        assert_eq!(body, "{}", "round {round}");
    }
}

// ── Output-path confinement ──

/// A run whose output escapes its sandbox root never reaches the CLI at all: the rewrite
/// fails and the run is refused in the CLI's own `error:` shape.
#[tokio::test]
async fn an_output_outside_the_confinement_root_is_refused_before_the_cli_runs() {
    let dir = stencil_mcp::temp::tempdir().expect("a temp dir");
    let root = dir.path().join("sandbox");
    std::fs::create_dir_all(&root).unwrap();
    let escaped = dir.path().join("escaped.png");
    let mut params: EditParams = serde_json::from_value(serde_json::json!({
        "blank": { "width": 4, "height": 4 },
        "output": escaped.to_string_lossy(),
        "overwrite": true,
    }))
    .expect("params should deserialize");
    params.confine_root = Some(root.to_string_lossy().into_owned());

    let err = stencil_mcp::pipeline::run_edit(&params)
        .await
        .expect_err("a destination outside the root must be refused")
        .to_string();
    assert!(err.starts_with("error: refusing to write outside"), "{err}");
    assert!(!escaped.exists(), "nothing was written");
}

/// And the flag really reaches the CLI: the same absolute destination, handed to the real
/// binary with `--confine-output`, is refused by the CLI itself.
#[tokio::test]
async fn the_cli_refuses_an_absolute_output_under_the_flag() {
    let _env = cli_env();
    let Ok(bin) = stencil_mcp::locate::find_cli() else {
        assert!(std::env::var_os("STENCIL_REQUIRE_LIVE").is_none(), "STENCIL_REQUIRE_LIVE is set but the stencil CLI was not found");
        eprintln!("skipping: stencil CLI not found (build it in cli/ or set STENCIL_CLI)");
        return;
    };
    let dir = stencil_mcp::temp::tempdir().expect("a temp dir");
    let out = dir.path().join("absolute.png");
    let mut command = tokio::process::Command::new(&bin);
    command.args(["--confine-output", "--blank", "4", "4"]).arg(&out);
    let run = command.output().await.expect("the CLI should run");
    let stderr = String::from_utf8_lossy(&run.stderr);
    assert!(!run.status.success() && !out.exists(), "{stderr}");
    assert!(
        stderr.contains("--confine-output: refusing to write outside"),
        "{stderr}"
    );
}
