//! Every place the CLI is run, by source scan. A run that can write hands the runner a
//! `confine` rewrite — `run.argv`, or the emit's `confined` — and the runs that write nothing
//! are the frozen list below. A new `runner.run*` call is in neither, so it fails here until it
//! is confined or its reason is written down.

use std::path::Path;

/// The first argument of each run that goes out unconfined, and why it may.
const WRITES_NOTHING: [(&str, &str, &str); 5] = [
    ("pipeline/inspect.rs", "argv", "--probe prints one document"),
    ("pipeline/inspect.rs", "argv", "a project read or --project-update writes on the server only"),
    ("pipeline/script.rs", "argv", "--script-check prints diagnostics"),
    ("pipeline/script.rs", "&confine::absolutize(argv)", "--script-plan prints its envelope"),
    ("plan/check.rs", "&argv", "--plan-check prints core's verdict on the reply it is fed"),
];

const CONFINED: [&str; 2] = ["&run.argv", "&confined"];

fn sources(dir: &Path, out: &mut Vec<std::path::PathBuf>) {
    for entry in std::fs::read_dir(dir).expect("a readable directory").flatten() {
        let path = entry.path();
        if path.is_dir() {
            sources(&path, out);
        } else if path.extension().is_some_and(|e| e == "rs") {
            out.push(path);
        }
    }
}

/// `(file, first argument)` of every `runner.run*(…)` call outside the runner itself.
fn spawn_sites() -> Vec<(String, String)> {
    let src = Path::new(env!("CARGO_MANIFEST_DIR")).join("src");
    let mut files = Vec::new();
    sources(&src, &mut files);
    files.sort();
    let mut sites = Vec::new();
    for path in files {
        let rel = path.strip_prefix(&src).unwrap().to_string_lossy().replace('\\', "/");
        if rel == "pipeline/runner.rs" {
            continue;
        }
        let text = std::fs::read_to_string(&path).expect("a readable source");
        for (at, _) in text.match_indices("runner.run") {
            let call = &text[at..];
            let name = |c: char| c.is_alphanumeric() || c == '_' || c == '.';
            let Some(open) = call.find('(').filter(|open| call[..*open].chars().all(name)) else {
                continue;
            };
            // Every run takes its argv first and something after it, so the comma ends it.
            let first = call[open + 1..].split(',').next().unwrap_or_default().trim();
            sites.push((rel.clone(), first.to_string()));
        }
    }
    sites
}

#[test]
fn every_cli_run_is_confined_or_listed_as_writing_nothing() {
    let sites = spawn_sites();
    let confined = sites.iter().filter(|(_, first)| CONFINED.contains(&first.as_str())).count();
    assert!(confined >= 6, "the scan lost the confined runs: {sites:?}");

    let mut open: Vec<(&str, &str)> = sites
        .iter()
        .filter(|(_, first)| !CONFINED.contains(&first.as_str()))
        .map(|(file, first)| (file.as_str(), first.as_str()))
        .collect();
    let mut listed: Vec<(&str, &str)> =
        WRITES_NOTHING.iter().map(|(file, first, _)| (*file, *first)).collect();
    open.sort_unstable();
    listed.sort_unstable();
    assert_eq!(open, listed, "an unconfined CLI run: confine it, or list why it writes nothing");
}

/// The children this server starts come from three places: the runner, and the two GUI launches.
#[test]
fn a_process_is_spawned_only_by_the_runner_and_the_gui_launches() {
    let src = Path::new(env!("CARGO_MANIFEST_DIR")).join("src");
    let mut files = Vec::new();
    sources(&src, &mut files);
    let mut spawning: Vec<String> = files
        .iter()
        .filter(|path| std::fs::read_to_string(path).unwrap().contains("Command::new"))
        .map(|path| path.strip_prefix(&src).unwrap().to_string_lossy().replace('\\', "/"))
        .collect();
    spawning.sort();
    assert_eq!(spawning, ["deliver/launch.rs", "deliver/mod.rs", "pipeline/runner.rs"]);
}
