//! `stencil_project_update`: change one project's metadata on an allowlisted collaboration
//! server through the CLI's `--project-update`, the operator's token in the child's environment,
//! and hand back the project as the server now holds it.

use schemars::JsonSchema;
use serde::Serialize;

use super::projects::{entry, ProjectMeta};
use super::{ok_result, Refuse, Step};
use crate::args::{self, ProjectUpdateParams};
use crate::config::Servers;
use crate::pipeline;
use crate::server::wire::CallToolResult;

/// The `stencil_project_update` payload: the server asked and the project after the write.
#[derive(Serialize, JsonSchema)]
pub struct UpdatePayload {
    server: String,
    project: ProjectMeta,
}

pub async fn run(
    servers: &Servers,
    params: ProjectUpdateParams,
) -> Step<CallToolResult> {
    let entry = entry(servers, params.server.as_deref()).refuse()?;
    let argv = args::build_project_update_argv(&entry.origin, &params).refuse()?;
    let tokens = Servers::child_tokens([entry]);
    let document = pipeline::run_projects(&argv, tokens.as_deref()).await.refuse()?;
    let origin = &entry.origin;
    let project: ProjectMeta = serde_json::from_value(document)
        .map_err(|e| format!("{origin} sent a project this tool cannot read: {e}"))
        .refuse()?;
    let (line, version) = (project.line(), project.version());
    let summary = format!("updated {line} on {} — now version {version}", entry.origin);
    Ok(ok_result(summary, UpdatePayload { server: entry.origin.clone(), project })?)
}
