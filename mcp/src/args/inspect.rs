//! The CLI's reporting modes (`cli/CONTRACT.md` §6): `--probe` and the project reads, each
//! one JSON document on stdout with nothing written.

use schemars::JsonSchema;
use serde::Deserialize;

use super::argv::{Argv, ArgvBuilder};
use super::errors::EditError;
use super::flags::{FLAG_INPUT, FLAG_LIST_PROJECTS, FLAG_PROBE, FLAG_PROJECT_INFO, FLAG_SERVER};
use super::script::dash_free;

/// `stencil --probe -i <input>`.
pub fn build_probe_argv(input: &str) -> Result<Argv, EditError> {
    dash_free("input", input)?;
    let mut b = ArgvBuilder::new();
    b.switch(FLAG_PROBE);
    b.opt(FLAG_INPUT, input.to_string());
    Ok(b.into_argv())
}

/// `stencil --server <origin> --list-projects`, or `--project-info <id>` for one project.
pub fn build_projects_argv(origin: &str, id: Option<&str>) -> Result<Argv, EditError> {
    dash_free("server", origin)?;
    let mut b = ArgvBuilder::new();
    b.opt(FLAG_SERVER, origin.to_string());
    match id {
        Some(id) => {
            dash_free("id", id)?;
            b.opt(FLAG_PROJECT_INFO, id.to_string());
        }
        None => b.switch(FLAG_LIST_PROJECTS),
    }
    Ok(b.into_argv())
}

/// Parameters for the `stencil_probe` tool — read an image's size, format and alpha.
#[derive(Debug, Deserialize, JsonSchema)]
pub struct ProbeParams {
    /// Image source: a local path or an `http(s)://` URL.
    pub input: String,
}

/// Parameters for the `stencil_projects` tool — list the projects on a collaboration server,
/// or read one project's metadata.
#[derive(Debug, Default, Deserialize, JsonSchema)]
pub struct ProjectsParams {
    /// The server: one of the operator's allowlisted origins. May be omitted when exactly one
    /// server is allowed.
    #[serde(default)]
    pub server: Option<String>,

    /// A project id to read (metadata only). Omit to list projects instead.
    #[serde(default)]
    pub id: Option<String>,

    /// Projects per page when listing, 1–500. Defaults to 50.
    #[serde(default)]
    pub limit: Option<u32>,

    /// The `next_cursor` of a previous page, to continue a listing.
    #[serde(default)]
    pub after: Option<String>,

    /// With `id`: also list the files the project stores, each kind with its format.
    #[serde(default)]
    pub files: bool,
}
