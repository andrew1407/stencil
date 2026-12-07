//! `stencil_script_emit`: the script rewritten as a runnable file for another surface, its
//! target picked by the output's extension (`cli/CONTRACT.md` §4.4).

use schemars::JsonSchema;
use serde::Serialize;

use super::ScriptFile;
use crate::args::{self, ScriptEmitParams};
use crate::confine::Roots;
use crate::pipeline::{self, ProcessRunner};
use crate::server::tools::{ok_result, Refuse, Step};
use crate::server::wire::CallToolResult;

/// The `stencil_script_emit` payload: the written file and its target (`python` or
/// `javascript`).
#[derive(Serialize, JsonSchema)]
pub struct EmitPayload {
    path: String,
    target: String,
}

pub async fn run(roots: &Roots, mut params: ScriptEmitParams) -> Step<CallToolResult> {
    let file = ScriptFile::from_source(&params.source, roots)?;
    let (root, output) = roots.place("output", &params.output).refuse()?;
    params.output = output.to_string_lossy().into_owned();
    let argv = args::build_emit_argv(&params, &file.path).refuse()?;
    let emitted = pipeline::script::emit(&ProcessRunner, &argv, &root).await.refuse()?;
    let summary = format!("wrote {} ({})", emitted.path, emitted.target);
    Ok(ok_result(summary, EmitPayload { path: emitted.path, target: emitted.target })?)
}
