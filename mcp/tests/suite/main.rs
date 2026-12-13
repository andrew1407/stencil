//! The integration suite as one test binary: every module below shares one build and one
//! process. Suites that set process-wide environment (`STENCIL_CLI` stubs and the like) or
//! that time a deadline stay their own binaries beside this folder, as do the walkers.
#[path = "../common/mod.rs"]
mod common;

mod args_test;
mod catalog_test;
mod config_servers_test;
mod confine_roots_test;
mod dispatch_test;
mod docker_context_test;
mod e2e_plancheck_test;
mod e2e_preview_test;
mod e2e_prompt_clip_test;
mod e2e_prompt_test;
mod e2e_script_modes_test;
mod e2e_script_test;
mod e2e_test;
mod imagesize_test;
mod layer_boundary_test;
mod layout_test;
mod llm_prompt_test;
mod llm_server_test;
mod llm_test;
mod llm_turn_test;
mod llm_variant_test;
mod llmtransport_guards_test;
mod llmtransport_test;
mod lowering_test;
mod outcome_scrape_test;
mod outcome_script_test;
mod outcome_test;
mod pipeline_capture_test;
mod pipeline_preview_test;
mod pipeline_probe_test;
mod pipeline_run_test;
mod pipeline_scrape_test;
mod pipeline_script_modes_test;
mod pipeline_script_test;
mod pipeline_test;
mod projects_test;
mod projects_write_test;
mod prompt_assembly_test;
mod registry_test;
mod spawn_sites_test;
mod temp_test;
mod text_golden_test;
mod timing_test;
mod tool_prose_test;
