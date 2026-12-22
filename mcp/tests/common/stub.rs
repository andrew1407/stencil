//! A `/bin/sh` stub standing in for the CLI, watched in the process table by its script path:
//! the shell running it gone (or a zombie awaiting its reap) proves the run killed it, with no
//! fixed wait that a loaded runner could outlast.

use std::path::Path;
use std::time::{Duration, Instant};

/// Whether some live process still runs `script`, by `ps`, which every unix runner carries.
fn running(script: &Path) -> bool {
    let table = std::process::Command::new("ps")
        .args(["-A", "-ww", "-o", "stat=", "-o", "args="])
        .output()
        .expect("ps lists the processes");
    let script = script.to_string_lossy();
    String::from_utf8_lossy(&table.stdout)
        .lines()
        .any(|row| !row.trim_start().starts_with('Z') && row.contains(script.as_ref()))
}

/// Wait for the shell running `script` to die; `cap` bounds only a hang, so it must stay well
/// under the stub's own sleep, or an abandoned shell would pass by finishing.
pub async fn ended(script: &Path, cap: Duration) -> bool {
    let deadline = Instant::now() + cap;
    while running(script) {
        if Instant::now() >= deadline {
            return false;
        }
        tokio::time::sleep(Duration::from_millis(20)).await;
    }
    true
}
