//! `stencil_prompt`: one LLM turn, its validated op-plan executed through the CLI
//! pipeline, wrapped in the contract-§7 auto-continuation loop.

mod clip_size;
mod execute;
mod merge;
mod pictures;
mod response;

use rmcp::model::CallToolResult;
use rmcp::ErrorData as McpError;

use crate::args::PromptParams;
use crate::config::Config;
use crate::confine::Roots;
use crate::llm;
use crate::llmtransport::{LlmTransport, PlainHttpTransport};
use crate::plan;
use crate::pipeline::progress;
use crate::server::tools::err_result;

pub use execute::execute_plan;
use execute::{attach, chat_once, execute_concurrently, judge, prepare_outputs};
use merge::{kept_or_error, merged_response};
use pictures::{picture_name, Pictures};
pub use response::{PromptPayload, PromptResult};

/// The tool's whole body: `output_dir` placed inside the roots and a local input admitted only
/// from inside them, then the flow below over the real plain-http transport.
pub async fn run(
    config: &Config,
    roots: &Roots,
    mut params: PromptParams,
) -> Result<CallToolResult, McpError> {
    if !params.output_dir.trim().is_empty() {
        match roots.place("output_dir", &params.output_dir) {
            Ok((_, dir)) => params.output_dir = dir.to_string_lossy().into_owned(),
            Err(message) => return Ok(err_result(message)),
        }
    }
    if let Some(input) = params.input.as_deref() {
        match roots.admit_read("input", input) {
            Ok(full) => params.input = Some(full),
            Err(message) => return Ok(err_result(message)),
        }
    }
    run_prompt(
        config,
        std::sync::Arc::new(PlainHttpTransport::new()),
        params,
    )
    .await
}

/// The whole `stencil_prompt` flow: one LLM turn, its validated op-plan executed, wrapped
/// in the §7 auto-continuation — a load-only plan re-sends the turn once, never twice.
pub async fn run_prompt(
    config: &Config,
    transport: std::sync::Arc<dyn LlmTransport>,
    params: PromptParams,
) -> Result<CallToolResult, McpError> {
    let PromptParams { prompt, input, output_dir, model, preview } = params;

    // The endpoint stays operator-configured on purpose: a caller-supplied base URL would
    // redirect STENCIL_LLM_API_KEY to any host. `model` is the only per-call override.
    let settings = match llm::LlmConfig::resolve(&config.llm, model.as_deref()) {
        Ok(settings) => settings,
        Err(message) => return Ok(err_result(message)),
    };
    if output_dir.trim().is_empty() {
        return Ok(err_result("`output_dir` must not be empty".to_string()));
    }

    let mut notes: Vec<String> = Vec::new();
    // §7 continuation state: round 2 re-sends the SAME prompt (plus the note) over the
    // image round 1 rendered; `first` keeps round 1's reply + written results.
    let mut text = prompt.clone();
    let mut round_input = input.clone();
    let mut first: Option<(String, Vec<PromptResult>)> = None;
    let mut pictures = Pictures::default();
    let preview_root = preview.then_some(output_dir.as_str());

    for round in 0..2 {
        let (images, system_suffix) = attach(&round_input, &mut notes).await;
        progress::report(format!("asking the LLM (round {})", round + 1));
        let mut plan =
            match judge(chat_once(&transport, &settings, &text, images, system_suffix).await).await {
                Ok((plan, reply)) => {
                    let name = picture_name(input.as_deref());
                    pictures.keep(&output_dir, name, (reply.images, reply.dropped), preview_root).await;
                    plan
                }
                Err(detail) => return kept_or_error(first, notes, detail, pictures),
            };
        notes.append(&mut plan.warnings);

        // Chat-only turn: return the text, write nothing. A turn that only ASKS lands here.
        if plan.actions.is_empty() && plan.variants.is_empty() {
            return merged_response(first, &plan, &notes, Vec::new(), pictures);
        }
        let requests =
            match prepare_outputs(&plan, round_input.as_deref(), &output_dir, &mut notes).await {
                Ok(requests) => requests,
                Err(detail) => return kept_or_error(first, notes, detail, pictures),
            };
        if requests.is_empty() {
            return merged_response(first, &plan, &notes, Vec::new(), pictures);
        }
        let results = match execute_concurrently(requests).await {
            Ok(results) => results,
            Err(detail) => return kept_or_error(first, notes, detail, pictures),
        };

        // §7 auto-continuation: a plan that only loaded a picture cannot have finished the
        // looking-work — re-send the turn once over the rendered base result.
        if round == 0 && plan::loads_without_tracing(&plan) {
            if let Some(base) = results.iter().find(|r| r.label.is_none() && r.width.is_some()) {
                round_input = Some(base.path.clone());
                // §7 auto-continuation: the cli console's wording — this tool is
                // single-turn like it, so no history carries the request.
                let note = llm::prompt_field("continuationNoteConsole");
                text = format!("{prompt}\n\n{note}");
                first = Some((plan.reply.clone(), results));
                continue;
            }
        }
        return merged_response(first, &plan, &notes, results, pictures);
    }
    unreachable!("the §7 continuation loop answers by round 2")
}
