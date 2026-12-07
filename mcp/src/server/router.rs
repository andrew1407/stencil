//! The tool table: each tool's name, prose, hints, parameter and payload types, and the body
//! in [`super::tools`] it runs — one row each, from which both `tools/list` and dispatch come.

use std::sync::LazyLock;

use serde::de::DeserializeOwned;
use serde_json::Value;

use super::tools::{
    edit, probe, project_file, project_update, projects, prompt, script, settle, source_site,
};
use super::wire::{input_schema, output_schema, CallToolResult, Hints, McpError, Tool};
use super::StencilServer;
use crate::args::{
    EditParams, ProbeParams, ProjectFileParams, ProjectUpdateParams, ProjectsParams, PromptParams,
    ScrapeParams, ScriptCheckParams, ScriptEmitParams, ScriptParams, ScriptPlanParams,
};
use crate::confine::Roots;

const READS: Hints = Hints { read_only: true, destructive: None, open_world: true };
const READS_LOCAL: Hints = Hints { read_only: true, destructive: None, open_world: false };
const WRITES: Hints = Hints { read_only: false, destructive: Some(true), open_world: true };
const WRITES_LOCAL: Hints = Hints { read_only: false, destructive: Some(true), open_world: false };
const ADDS: Hints = Hints { read_only: false, destructive: Some(false), open_world: true };

macro_rules! tools {
    ($($name:ident($params:ty) -> $payload:ty, $hints:expr, |$server:ident, $roots:ident, $p:ident| $body:expr;)*) => {
        static TOOLS: LazyLock<Vec<Tool>> = LazyLock::new(|| {
            let mut tools = vec![$(Tool::new(
                stringify!($name),
                include_str!(concat!("../../toolDescriptions/", stringify!($name), ".txt")),
                $hints,
                input_schema::<$params>(),
                output_schema::<$payload>(),
            ),)*];
            tools.sort_by_key(|tool| tool.name);
            tools
        });

        /// Run the tool `name` (one [`tools`] lists) on its deserialized `arguments`.
        pub async fn call(
            server: &StencilServer,
            roots: Roots,
            name: &str,
            arguments: Value,
        ) -> Result<CallToolResult, McpError> {
            match name {
                $(stringify!($name) => {
                    let $p: $params = match parse(arguments) {
                        Ok(params) => params,
                        Err(refusal) => return Ok(refusal),
                    };
                    let ($server, $roots) = (server, &roots);
                    $body
                })*
                _ => Err(not_found()),
            }
        }
    };
}

tools! {
    stencil_edit(EditParams) -> edit::EditPayload<'static>, WRITES,
        |s, roots, p| settle(edit::run(&s.config, roots, p).await);
    stencil_probe(ProbeParams) -> probe::ProbePayload, READS,
        |_s, roots, p| settle(probe::run(roots, p).await);
    stencil_prompt(PromptParams) -> prompt::PromptPayload<'static>, WRITES,
        |s, roots, p| prompt::run(&s.config, roots, p).await;
    stencil_script(ScriptParams) -> script::ScriptPayload<'static>, WRITES,
        |_s, roots, p| settle(script::run(roots, p).await);
    stencil_script_check(ScriptCheckParams) -> script::check::CheckPayload<'static>, READS_LOCAL,
        |_s, roots, p| settle(script::check::run(roots, p).await);
    stencil_script_plan(ScriptPlanParams) -> script::plan::PlanPayload, READS,
        |_s, roots, p| settle(script::plan::run(roots, p).await);
    stencil_script_emit(ScriptEmitParams) -> script::emit::EmitPayload, WRITES_LOCAL,
        |_s, roots, p| settle(script::emit::run(roots, p).await);
    source_site(ScrapeParams) -> source_site::ScrapePayload<'static>, ADDS,
        |_s, roots, p| settle(source_site::run(roots, p).await);
    stencil_projects(ProjectsParams) -> projects::ProjectsPayload, READS,
        |s, _roots, p| settle(projects::run(&s.config.servers, p).await);
    stencil_project_update(ProjectUpdateParams) -> project_update::UpdatePayload, WRITES,
        |s, _roots, p| settle(project_update::run(&s.config.servers, p).await);
    stencil_project_file(ProjectFileParams) -> project_file::FilePayload, WRITES,
        |s, roots, p| settle(project_file::run(&s.config.servers, roots, p).await);
}

/// Every tool, sorted by name.
pub fn tools() -> &'static [Tool] {
    &TOOLS
}

/// The listed tool `name`, or the JSON-RPC error an unknown one answers with.
pub fn find(name: &str) -> Result<&'static Tool, McpError> {
    tools().iter().find(|tool| tool.name == name).ok_or_else(not_found)
}

fn not_found() -> McpError {
    McpError::invalid_params("tool not found")
}

/// `arguments` as the tool's parameters, or the tool error a client reads when they do not fit.
fn parse<T: DeserializeOwned>(arguments: Value) -> Result<T, CallToolResult> {
    let arguments = if arguments.is_null() { Value::Object(Default::default()) } else { arguments };
    serde_json::from_value(arguments).map_err(|e| {
        super::tools::err_result(format!("failed to deserialize parameters: {e}"))
    })
}
