//! `stencil_prompt`'s read fence where a URL's spelling is also a relative path: `https://../x`
//! names a file once a directory called `https:` sits in the working directory. The proof needs
//! that directory, so this binary sets the process CWD.
#![cfg(unix)]

mod common;
use common::llm::{prompt_params, SequenceTransport, FIXTURE};

use stencil_mcp::config::Config;
use stencil_mcp::confine::Roots;
use stencil_mcp::server::run_prompt;

#[tokio::test]
async fn a_url_input_is_never_opened_as_a_local_file() {
    let dir = stencil_mcp::temp::tempdir().unwrap();
    let cwd = dir.path().join("cwd");
    std::fs::create_dir_all(cwd.join("https:")).unwrap();
    std::fs::copy(FIXTURE, dir.path().join("secret.png")).unwrap();
    std::env::set_current_dir(&cwd).unwrap();
    let url = "https://../../secret.png";
    assert!(std::path::Path::new(url).is_file(), "the URL also names the file outside the root");

    let admitted = Roots::new([cwd.clone()]).unwrap().admit_read("input", url).unwrap();
    assert_eq!(admitted, url, "a URL rides to the CLI's fetch guard unchanged");
    let transport = SequenceTransport::replying(&[r#"{"version":1,"reply":"ok","actions":[]}"#]);
    let mut params = prompt_params("describe it", &cwd.join("out").to_string_lossy());
    params.input = Some(admitted);
    // The reply is judged through the CLI, which may be absent; the request is what matters.
    let _ = run_prompt(&Config::default(), transport.clone(), params).await;

    assert_eq!(transport.call_count(), 1);
    let user = &transport.body(0)["messages"][1];
    assert!(user.get("images").is_none(), "the file behind the URL's spelling was sent: {user}");
}
