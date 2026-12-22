//! A plan's several runs: §1 variant leniency — a misplaced top-level-only op costs the
//! VARIANT, not the turn — and the fan-out that executes what is left, against the slow
//! recording runner in `common::cli`.

use crate::common;
use common::e2e::cli_present;
use common::cli::SlowCli;
use common::llm::{prompt_params, summary_and_payload, SequenceTransport, FIXTURE};

use std::time::Duration;

use stencil_mcp::config::Config;
use stencil_mcp::plan::EditRequest;
use stencil_mcp::server::{execute_plan, run_prompt};

#[tokio::test]
async fn a_variant_with_a_misplaced_op_is_dropped_and_the_rest_of_the_turn_is_delivered() {
    if !cli_present() {
        return;
    }
    let dir = stencil_mcp::temp::tempdir().unwrap();
    let transport = SequenceTransport::replying(&[
        r##"{"version":1,"reply":"Two takes.","actions":[{"op":"blank","color":"#ffffff","format":"a6"}],
            "variants":[{"label":"kept","actions":[{"op":"save","name":"p"}]},
                        {"label":"sepia","actions":[{"op":"filter","mode":"sepia"}]}]}"##,
    ]);

    let result = run_prompt(
        &Config::default(),
        transport.clone(),
        prompt_params("blank page, two takes", &dir.path().to_string_lossy()),
    )
    .await
    .unwrap();

    // The base actions and the well-formed variant both ran; the warning reaches the
    // caller as a note on the summary and in the payload, naming the dropped variant.
    let (summary, payload) = summary_and_payload(&result);
    assert_eq!(payload["reply"], "Two takes.");
    assert_eq!(payload["results"].as_array().unwrap().len(), 2);
    let note = payload["notes"][0].as_str().unwrap();
    assert!(
        note.contains("variant 1 (\"kept\")") && note.contains("top-level action only (§2.1)"),
        "{note}"
    );
    assert!(summary.contains(note), "{summary}");
}

#[tokio::test]
async fn a_plan_that_was_only_a_misplaced_variant_answers_with_a_reply_and_a_warning() {
    // Core judges the plan, so even a turn that runs nothing needs the CLI.
    if !cli_present() {
        return;
    }
    let dir = stencil_mcp::temp::tempdir().unwrap();
    let transport = SequenceTransport::replying(&[
        r##"{"version":1,"reply":"Saved it.","variants":[
            {"label":"saved","actions":[{"op":"save","name":"p"}]}]}"##,
    ]);

    let result = run_prompt(
        &Config::default(),
        transport.clone(),
        prompt_params("save it", &dir.path().to_string_lossy()),
    )
    .await
    .unwrap();

    // Nothing left to execute — a normal reply plus the warning, never a tool error.
    let (summary, payload) = summary_and_payload(&result);
    assert_eq!(payload["reply"], "Saved it.");
    assert!(payload["results"].as_array().unwrap().is_empty());
    let note = payload["notes"][0].as_str().unwrap();
    assert!(note.contains("variant 1 (\"saved\")"), "{note}");
    assert_eq!(summary, format!("Saved it.\n{note}"));
}

// ── the fan-out ──

/// One run of the plan, confined to and writing into the test's own directory.
fn request(label: Option<&str>, dir: &stencil_mcp::temp::TempDir, name: &str) -> EditRequest {
    let output = dir.path().join(name).to_string_lossy().into_owned();
    let mut params: stencil_mcp::args::EditParams =
        serde_json::from_value(serde_json::json!({"input": FIXTURE, "output": output}))
            .expect("params should deserialize");
    params.confine_root = Some(dir.path().to_string_lossy().into_owned());
    EditRequest { label: label.map(str::to_string), project: false, params }
}

/// The runs go out together and come back in REQUEST order whatever order they finish in —
/// here the first request is the slowest, so a completion-ordered reply would invert them.
#[tokio::test]
async fn the_plan_runs_overlap_and_keep_their_request_order() {
    let runner = SlowCli::with_delays(&[90, 60, 30]);
    let dir = stencil_mcp::temp::tempdir().unwrap();
    let requests = vec![
        request(None, &dir, "base.png"),
        request(Some("sepia"), &dir, "sepia.png"),
        request(Some("bw"), &dir, "bw.png"),
    ];

    let results = execute_plan(runner.clone(), requests).await.expect("every run succeeds");

    let labels: Vec<Option<String>> = results.iter().map(|r| r.label.clone()).collect();
    assert_eq!(labels, vec![None, Some("sepia".into()), Some("bw".into())]);
    assert!(results[0].path.ends_with("base.png"), "{}", results[0].path);
    assert!(results[2].path.ends_with("bw.png"), "{}", results[2].path);
    assert_eq!(runner.peak(), 3, "the runs were serialized, not fanned out");
    assert_eq!(runner.finished(), 3);
}

/// A cancelled tool call must take its CLI children with it. The call wrapper cancels by
/// DROPPING the tool future, so the runs have to be aborted with it — never left detached.
#[tokio::test]
async fn a_dropped_call_aborts_the_runs_instead_of_detaching_them() {
    let runner = SlowCli::with_delays(&[60_000, 60_000]);
    let dir = stencil_mcp::temp::tempdir().unwrap();
    let requests = vec![request(None, &dir, "base.png"), request(Some("sepia"), &dir, "sepia.png")];

    let mut call = Box::pin(execute_plan(runner.clone(), requests));
    tokio::select! {
        biased;
        () = until(|| runner.started() == 2) => {}
        _ = &mut call => panic!("the runs should still have been in flight"),
    }
    drop(call);

    // Each run task holds a clone of the runner: a detached run would keep it for its full minute.
    until(|| std::sync::Arc::strong_count(&runner) == 1).await;
    assert_eq!(runner.finished(), 0, "an aborted run must never reach the end of its CLI call");
}

/// Wait for `done`; the cap only turns a hang into a failure.
async fn until(done: impl Fn() -> bool) {
    let deadline = std::time::Instant::now() + Duration::from_secs(20);
    while !done() {
        assert!(std::time::Instant::now() < deadline, "the condition never held");
        tokio::time::sleep(Duration::from_millis(5)).await;
    }
}
