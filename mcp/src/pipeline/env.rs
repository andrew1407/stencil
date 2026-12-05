//! What a spawned child keeps of this process's environment: an allowlist, so
//! `STENCIL_LLM_*`, the server tokens and any other secret here never reach a CLI run, the
//! desktop app or the OS opener.

use std::ffi::OsString;

/// A CLI child's allowlist; a run's own server tokens are added back by name.
const CHILD_ENV: [&str; 19] = [
    "PATH", "HOME", "TMPDIR", "TMP", "TEMP", "LANG", "SYSTEMROOT",
    "http_proxy", "https_proxy", "no_proxy", "all_proxy",
    "HTTP_PROXY", "HTTPS_PROXY", "NO_PROXY", "ALL_PROXY",
    "SSL_CERT_FILE", "SSL_CERT_DIR", "NO_COLOR", "DEVELOPER_DIR",
];

/// What a GUI launch needs beyond [`CHILD_ENV`]: the user, the display and session bus, and
/// the Windows profile.
const GUI_ENV: [&str; 16] = [
    "USER", "LOGNAME", "USERNAME", "SHELL", "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY",
    "DBUS_SESSION_BUS_ADDRESS", "__CF_USER_TEXT_ENCODING",
    "WINDIR", "APPDATA", "LOCALAPPDATA", "USERPROFILE", "SYSTEMDRIVE", "COMSPEC", "PATHEXT",
];

const GUI_PREFIXES: [&str; 3] = ["LC_", "XDG_", "QT_"];

/// The allowlisted slice of `vars` for a CLI child: [`CHILD_ENV`] plus every `LC_*`.
pub fn child_env(vars: impl Iterator<Item = (OsString, OsString)>) -> Vec<(OsString, OsString)> {
    keep(vars, &[&CHILD_ENV], &["LC_"])
}

/// The allowlisted slice of `vars` for the desktop app and the OS opener.
pub fn gui_env(vars: impl Iterator<Item = (OsString, OsString)>) -> Vec<(OsString, OsString)> {
    keep(vars, &[&CHILD_ENV, &GUI_ENV], &GUI_PREFIXES)
}

/// Windows spells one variable `Path`, `PATH` or `windir`, so every name compares
/// case-insensitively, prefixes included.
fn keep(
    vars: impl Iterator<Item = (OsString, OsString)>,
    lists: &[&[&str]],
    prefixes: &[&str],
) -> Vec<(OsString, OsString)> {
    let listed =
        |name: &str| lists.iter().copied().flatten().any(|k| k.eq_ignore_ascii_case(name));
    let prefixed = |name: &str| {
        let head = |p: &&str| name.get(..p.len()).is_some_and(|h| h.eq_ignore_ascii_case(p));
        prefixes.iter().any(head)
    };
    vars.filter(|(name, _)| name.to_str().is_some_and(|n| listed(n) || prefixed(n))).collect()
}
