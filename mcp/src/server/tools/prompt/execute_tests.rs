//! What a round makes on disk before its runs start.

use super::*;

fn save_into(path: &str) -> plan::OpPlan {
    let doc = serde_json::json!({"status": "valid", "reply": "x", "actions": [
        {"op": "blank", "color": "white"},
        {"op": "save", "name": "p", "path": path},
    ]});
    plan::from_result(&doc.to_string()).unwrap()
}

/// The CLI's `--confine-output` refuses the write itself; the directories made ahead of the
/// run must stop at the same fence.
#[cfg(unix)]
#[tokio::test]
async fn a_save_path_through_a_link_makes_no_directory_outside_output_dir() {
    let dir = crate::temp::tempdir().unwrap();
    let (out, outside) = (dir.path().join("out"), dir.path().join("outside"));
    std::fs::create_dir_all(&out).unwrap();
    std::fs::create_dir_all(&outside).unwrap();
    std::os::unix::fs::symlink(&outside, out.join("link")).unwrap();
    let out = out.to_string_lossy();

    let error =
        prepare_outputs(&save_into("link/deep"), None, &out, &mut Vec::new()).await.unwrap_err();
    assert!(error.contains("leaves output_dir through a symbolic link"), "{error}");
    assert_eq!(std::fs::read_dir(&outside).unwrap().count(), 0, "a directory was made outside");

    let made = prepare_outputs(&save_into("kept/deep"), None, &out, &mut Vec::new()).await.unwrap();
    assert!(std::path::Path::new(&made[1].params.output).parent().unwrap().is_dir());
}
