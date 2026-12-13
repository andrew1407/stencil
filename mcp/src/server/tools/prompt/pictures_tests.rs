//! The pictures a prompt turn writes (`llm-chat.md` §14.5): names, free names, the decode-time
//! drop and the payload a calling agent reads.

use super::*;
use crate::llm::REPLY_IMAGES;
use crate::plan::OpPlan;
use crate::server::testwire::{payload_of, summary_of};
use crate::server::tools::prompt::response::prompt_response;

const PNG_1X1: &str =
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==";

fn png(data: &str) -> ImageAttachment {
    ImageAttachment { media_type: "image/png".into(), data: data.into() }
}

/// A PNG header claiming `width` x 1, enough for the header read.
fn png_of_size(width: u32, height: u32) -> ImageAttachment {
    let mut bytes = crate::base64::decode(PNG_1X1).unwrap();
    bytes[16..20].copy_from_slice(&width.to_be_bytes());
    bytes[20..24].copy_from_slice(&height.to_be_bytes());
    png(&crate::base64::encode(bytes))
}

fn png_of_width(width: u32) -> ImageAttachment {
    png_of_size(width, 1)
}

#[test]
fn a_picture_is_named_after_the_input_else_generated_image() {
    assert_eq!(picture_name(Some("/work/cat.png")), "cat (generated)");
    assert_eq!(picture_name(Some("https://x.test/a/dog.jpg?s=2#f")), "dog (generated)");
    assert_eq!(picture_name(Some("plan.stencil")), "plan (generated)");
    assert_eq!(picture_name(None), GENERATED_IMAGE);
    assert_eq!(picture_name(Some("https://x.test/")), GENERATED_IMAGE);
    assert_eq!(picture_name(Some("")), GENERATED_IMAGE);
}

#[test]
fn the_dropped_line_spells_its_count() {
    assert_eq!(dropped_line(0), None);
    assert_eq!(
        dropped_line(1).unwrap(),
        "1 picture from the model was dropped (unsupported or too large)"
    );
    assert_eq!(
        dropped_line(3).unwrap(),
        "3 pictures from the model were dropped (unsupported or too large)"
    );
}

#[test]
fn pictures_land_under_free_names_and_never_replace_a_file() {
    let dir = crate::temp::tempdir().unwrap();
    let taken = dir.path().join("cat (generated).png");
    std::fs::write(&taken, b"mine").unwrap();
    let mut pictures = Pictures::default();
    let webp = ImageAttachment {
        media_type: "image/webp".into(),
        data: "UklGRiQAAABXRUJQVlA4TBgAAAAvAAAAAAfQ//73v/+BiOh/AAA=".into(),
    };
    pictures.write(dir.path(), "cat (generated)", vec![png(PNG_1X1), png(PNG_1X1), webp], 1);

    assert_eq!(std::fs::read(&taken).unwrap(), b"mine", "an existing file is never replaced");
    let names: Vec<String> = pictures
        .written
        .iter()
        .map(|p| Path::new(&p.path).file_name().unwrap().to_string_lossy().into_owned())
        .collect();
    assert_eq!(names, ["cat (generated) 2.png", "cat (generated) 3.png", "cat (generated).webp"]);
    assert_eq!((pictures.written[0].width, pictures.written[0].height), (Some(1), Some(1)));
    assert_eq!(pictures.written[0].kind, "picture");
    assert_eq!(pictures.dropped, 1);
    let bytes = std::fs::read(&pictures.written[0].path).unwrap();
    assert_eq!(bytes, crate::base64::decode(PNG_1X1).unwrap());
}

#[test]
fn an_unmeasurable_or_oversized_picture_is_dropped_at_decode() {
    let dir = crate::temp::tempdir().unwrap();
    let mut pictures = Pictures::default();
    let stub_jpeg = ImageAttachment { media_type: "image/jpeg".into(), data: "/9j/4AAQSkZJRgABAQAAAQAB".into() };
    let max = REPLY_IMAGES.max_side;
    let images = vec![stub_jpeg, png_of_width(max + 1), png_of_width(max)];
    pictures.write(dir.path(), GENERATED_IMAGE, images, 0);

    assert_eq!(pictures.dropped, 2);
    assert_eq!(pictures.written.len(), 1);
    assert_eq!(pictures.written[0].width, Some(max));
    assert_eq!(std::fs::read_dir(dir.path()).unwrap().count(), 1, "nothing written for a drop");
}

#[test]
fn a_picture_within_max_side_but_past_max_pixels_is_dropped() {
    let dir = crate::temp::tempdir().unwrap();
    let mut pictures = Pictures::default();
    let side = REPLY_IMAGES.max_side;
    assert!(u64::from(side) * u64::from(side) > REPLY_IMAGES.max_pixels, "the caps no longer leave a square past maxPixels");
    let fits = u32::try_from(REPLY_IMAGES.max_pixels / u64::from(side)).unwrap();
    pictures.write(dir.path(), GENERATED_IMAGE, vec![png_of_size(side, side), png_of_size(side, fits)], 0);

    assert_eq!(pictures.dropped, 1, "maxPixels counts width x height, as on every surface");
    assert_eq!((pictures.written[0].width, pictures.written[0].height), (Some(side), Some(fits)));
}

#[test]
fn the_payload_lists_each_picture_and_the_dropped_count() {
    let dir = crate::temp::tempdir().unwrap();
    let mut pictures = Pictures::default();
    pictures.write(dir.path(), GENERATED_IMAGE, vec![png(PNG_1X1)], 2);
    let path = pictures.written[0].path.clone();
    let plan = OpPlan {
        reply: "Here is a cat.".into(),
        actions: vec![],
        variants: vec![],
        warnings: vec![],
        chat_only: true,
        ask: None,
    };
    let result = prompt_response(&plan, &[], &[], pictures).unwrap();

    assert_eq!(
        summary_of(&result),
        format!(
            "Here is a cat.\nwrote {path} (1x1)\n\
             2 pictures from the model were dropped (unsupported or too large)"
        )
    );
    let payload = payload_of(&result);
    assert_eq!(
        payload["pictures"],
        serde_json::json!([{ "path": path, "kind": "picture", "mediaType": "image/png", "width": 1, "height": 1 }])
    );
    assert_eq!(payload["pictures_dropped"], 2);
    assert_eq!(result.content.len(), 2, "no image block without preview");
}

#[test]
fn nothing_kept_writes_nothing_and_creates_no_directory() {
    let dir = crate::temp::tempdir().unwrap();
    let out = dir.path().join("never");
    let mut pictures = Pictures::default();
    pictures.write(&out, GENERATED_IMAGE, vec![], 1);
    assert!(!out.exists());
    assert_eq!(pictures.dropped, 1);
}

/// A GIF's base64 with its logical screen set to `width` x 1.
fn gif_of_width(width: u16) -> ImageAttachment {
    let mut bytes = crate::base64::decode("R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==").unwrap();
    bytes[6..8].copy_from_slice(&width.to_le_bytes());
    ImageAttachment { media_type: "image/gif".into(), data: crate::base64::encode(bytes) }
}

#[test]
fn clips_are_written_as_they_came_and_listed_as_clips() {
    let dir = crate::temp::tempdir().unwrap();
    let mut pictures = Pictures::default();
    let mp4 = ImageAttachment { media_type: "video/mp4".into(), data: "AAAAGGZ0eXBpc29tAAACAGlzb20=".into() };
    let max = u16::try_from(REPLY_IMAGES.max_side).unwrap();
    pictures.write(dir.path(), "cat (generated)", vec![gif_of_width(3), mp4, gif_of_width(max + 1)], 0);

    assert_eq!(pictures.dropped, 1, "a GIF past maxSide is dropped");
    let listed: Vec<_> = pictures.written.iter().map(|p| (p.kind, p.media_type.as_str(), p.width)).collect();
    assert_eq!(listed, [("clip", "image/gif", Some(3)), ("clip", "video/mp4", None)]);
    assert!(pictures.written[1].path.ends_with("cat (generated).mp4"));
    let bytes = std::fs::read(&pictures.written[1].path).unwrap();
    assert_eq!(bytes, crate::base64::decode("AAAAGGZ0eXBpc29tAAACAGlzb20=").unwrap());

    let mut summary = String::new();
    pictures.summary(&mut summary);
    let mp4_path = &pictures.written[1].path;
    assert!(summary.contains(&format!("(3x1)\nwrote {mp4_path}\n")), "{summary}");
    let listed = serde_json::to_value(&pictures.written[1]).unwrap();
    assert_eq!(listed, serde_json::json!({ "path": mp4_path, "kind": "clip", "mediaType": "video/mp4" }));
}
