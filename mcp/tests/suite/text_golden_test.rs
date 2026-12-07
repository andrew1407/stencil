//! The MCP server's user-facing prose, as a client receives it: every listed tool description is
//! its `toolDescriptions/*.txt` source verbatim, and the `initialize` instructions match their
//! golden (rewrite with `MCP_UPDATE_GOLDENS=1 cargo test`).

use stencil_mcp::server::wire::Handler;
use stencil_mcp::server::StencilServer;

const GOLDENS_DIR: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/tests/goldens");
const SOURCES_DIR: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/toolDescriptions");

/// Compare against `tests/goldens/{name}`, or rewrite it when `MCP_UPDATE_GOLDENS=1`.
fn check(name: &str, actual: &str) {
    let path = format!("{GOLDENS_DIR}/{name}");
    if std::env::var("MCP_UPDATE_GOLDENS").as_deref() == Ok("1") {
        std::fs::create_dir_all(GOLDENS_DIR).expect("create the goldens dir");
        std::fs::write(&path, actual).unwrap_or_else(|e| panic!("cannot write {path}: {e}"));
        return;
    }
    let expected = std::fs::read_to_string(&path).unwrap_or_else(|e| {
        panic!("cannot read {path}: {e} — rerun with MCP_UPDATE_GOLDENS=1")
    });
    if expected == actual {
        return;
    }
    panic!(
        "golden {name} differs (MCP_UPDATE_GOLDENS=1 to rewrite):\n{}",
        diff(&expected, actual)
    );
}

/// The listed description is the file the tool table `include_str!`s, unaltered.
fn same_as_source(name: &str, actual: &str) {
    let path = format!("{SOURCES_DIR}/{name}");
    let expected = std::fs::read_to_string(&path).unwrap_or_else(|e| panic!("cannot read {path}: {e}"));
    assert!(expected == actual, "tool description {name} is not its source:\n{}", diff(&expected, actual));
}

/// The first few differing lines, so a failure names the wording that moved.
fn diff(expected: &str, actual: &str) -> String {
    let want: Vec<&str> = expected.lines().collect();
    let got: Vec<&str> = actual.lines().collect();
    let mut out = String::new();
    let mut shown = 0;
    for i in 0..want.len().max(got.len()) {
        let (w, g) = (want.get(i).unwrap_or(&"<eof>"), got.get(i).unwrap_or(&"<eof>"));
        if w == g || shown >= 12 {
            continue;
        }
        out.push_str(&format!("  line {}:\n    want {w}\n    got  {g}\n", i + 1));
        shown += 1;
    }
    if shown == 0 {
        out.push_str(&format!(
            "  identical line-wise; lengths {} vs {}\n",
            expected.len(),
            actual.len()
        ));
    }
    out
}

#[test]
fn the_tool_descriptions_are_their_sources() {
    let tools = StencilServer::default().list_tools();
    let sources = std::fs::read_dir(SOURCES_DIR).expect("the shards").count();
    assert_eq!(tools.len(), sources, "one listed tool per toolDescriptions/*.txt");
    for tool in tools {
        same_as_source(&format!("{}.txt", tool.name), tool.description);
    }
}

#[test]
fn the_server_instructions_match_their_golden() {
    let info = StencilServer::default().info();
    let instructions = info["instructions"].as_str().expect("initialize carries instructions");
    check("instructions.txt", instructions);
}
