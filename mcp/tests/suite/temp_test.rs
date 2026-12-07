//! `stencil_mcp::temp`: exclusive creation, owner-only modes, and removal on drop.

use std::io::Write;
use stencil_mcp::temp::{self, NamedTempFile};

#[test]
fn a_temp_file_takes_its_prefix_and_suffix_and_is_gone_on_drop() {
    let mut file = temp::tempfile("stencil-t-", ".json").unwrap();
    let path = file.path().to_path_buf();
    let name = path.file_name().unwrap().to_string_lossy().into_owned();
    assert!(name.starts_with("stencil-t-") && name.ends_with(".json") && name.len() == 21, "{name}");
    file.write_all(b"{}").unwrap();
    file.flush().unwrap();
    assert_eq!(std::fs::read(&path).unwrap(), b"{}");
    drop(file);
    assert!(!path.exists());
}

#[test]
fn a_temp_dir_is_removed_with_its_contents_unless_kept() {
    let dir = temp::tempdir().unwrap();
    let path = dir.path().to_path_buf();
    std::fs::create_dir(path.join("nested")).unwrap();
    std::fs::write(path.join("nested/a.png"), b"x").unwrap();
    drop(dir);
    assert!(!path.exists());

    let kept = temp::tempdir().unwrap().keep();
    assert!(kept.is_dir());
    std::fs::remove_dir(&kept).unwrap();
}

#[test]
fn names_never_repeat_and_land_in_the_directory_given() {
    let root = temp::tempdir().unwrap();
    let files: Vec<NamedTempFile> =
        (0..200).map(|_| temp::tempfile_in(root.path(), ".tmp", "").unwrap()).collect();
    let mut names: Vec<_> = files.iter().map(|f| f.path().to_path_buf()).collect();
    assert!(names.iter().all(|p| p.parent() == Some(root.path())));
    names.sort();
    names.dedup();
    assert_eq!(names.len(), 200);
    drop(files);
    assert_eq!(std::fs::read_dir(root.path()).unwrap().count(), 0, "every file removed on drop");
}

#[test]
fn a_missing_parent_is_an_error_not_a_panic() {
    let root = temp::tempdir().unwrap();
    assert!(temp::tempfile_in(root.path().join("absent"), ".tmp", "").is_err());
    assert!(temp::tempdir_in(root.path().join("absent"), ".tmp").is_err());
}

#[cfg(unix)]
#[test]
fn files_and_dirs_are_owner_only() {
    use std::os::unix::fs::PermissionsExt;
    let file = temp::tempfile(".tmp", "").unwrap();
    let dir = temp::tempdir().unwrap();
    let mode = |p: &std::path::Path| std::fs::metadata(p).unwrap().permissions().mode() & 0o777;
    assert_eq!(mode(file.path()), 0o600);
    assert_eq!(mode(dir.path()), 0o700);
}
