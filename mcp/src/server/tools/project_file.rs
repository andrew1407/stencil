//! `stencil_project_file`: download one file a project stores on an allowlisted collaboration
//! server into the call's roots, through the CLI's `--project-file` spawned confined like an
//! edit, `--no-clobber` unless the caller asks to overwrite.

use schemars::JsonSchema;
use serde::{Deserialize, Serialize};

use super::projects::entry;
use super::{ok_result, Refuse, Step};
use crate::args::{self, ProjectFileParams};
use crate::config::Servers;
use crate::confine::Roots;
use crate::pipeline;
use crate::server::wire::CallToolResult;

/// The `stencil_project_file` payload: what was fetched and where it now lies.
#[derive(Serialize, Deserialize, JsonSchema)]
pub struct FilePayload {
    #[serde(default)]
    server: String,
    id: String,
    kind: String,
    /// The absolute path written, inside the roots.
    path: String,
    bytes: u64,
    /// The format the file's first bytes name (`png`, `jpg`, …), when they name one.
    format: Option<String>,
}

pub async fn run(
    servers: &Servers,
    roots: &Roots,
    params: ProjectFileParams,
) -> Step<CallToolResult> {
    let entry = entry(servers, params.server.as_deref()).refuse()?;
    if params.output.starts_with('-') {
        Err(args::EditError::DashValue("output", params.output.clone())).refuse()?;
    }
    let (root, output) = roots.place("output", &params.output).refuse()?;
    let output = output.to_string_lossy().into_owned();
    let argv = args::build_project_file_argv(&entry.origin, &params, &output).refuse()?;
    let tokens = Servers::child_tokens([entry]);
    let root = root.to_string_lossy();
    let document = pipeline::run_project_file(&argv, &root, tokens.as_deref()).await.refuse()?;
    let mut payload: FilePayload = serde_json::from_value(document)
        .map_err(|e| format!("the stencil CLI's download report is unreadable: {e}"))
        .refuse()?;
    payload.server = entry.origin.clone();
    let format = payload.format.as_deref().unwrap_or("unknown format");
    let summary = format!(
        "wrote {} ({} bytes, {format}) — the {} file of {} on {}",
        payload.path, payload.bytes, payload.kind, payload.id, payload.server
    );
    Ok(ok_result(summary, payload)?)
}
