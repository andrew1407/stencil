//! Clip frame sizes from synthetic containers: an MP4 whose audio track comes first, a version-1
//! `tkhd`, a WebM with an unknown-size Segment, and headers that say nothing.


use super::*;

fn mp4_box(kind: &[u8; 4], body: &[u8]) -> Vec<u8> {
    let mut out = ((body.len() + 8) as u32).to_be_bytes().to_vec();
    out.extend_from_slice(kind);
    out.extend_from_slice(body);
    out
}

fn tkhd(version: u8, width: u32, height: u32) -> Vec<u8> {
    let at = if version == 1 { 88 } else { 76 };
    let mut body = vec![0u8; at + 8];
    body[0] = version;
    body[at..at + 4].copy_from_slice(&(width << 16).to_be_bytes());
    body[at + 4..at + 8].copy_from_slice(&(height << 16).to_be_bytes());
    mp4_box(b"tkhd", &body)
}

fn mp4(tracks: &[Vec<u8>]) -> Vec<u8> {
    let mut moov = mp4_box(b"mvhd", &[0; 100]);
    for t in tracks {
        moov.extend(mp4_box(b"trak", t));
    }
    let mut file = mp4_box(b"ftyp", b"isom\0\0\x02\0isomiso2");
    file.extend(mp4_box(b"mdat", &[7; 32]));
    file.extend(mp4_box(b"moov", &moov));
    file
}

#[test]
fn an_mp4_answers_from_its_first_visual_track() {
    let audio = tkhd(0, 0, 0);
    assert_eq!(frame_size("video/mp4", &mp4(&[audio, tkhd(0, 640, 360)])), Some((640, 360)));
    assert_eq!(frame_size("video/mp4", &mp4(&[tkhd(1, 1920, 1080)])), Some((1920, 1080)));
}

#[test]
fn an_mp4_without_a_sized_track_or_cut_short_says_nothing() {
    assert_eq!(frame_size("video/mp4", &mp4(&[tkhd(0, 0, 0)])), None);
    let whole = mp4(&[tkhd(0, 640, 360)]);
    assert_eq!(frame_size("video/mp4", &whole[..whole.len() - 4]), None);
    assert_eq!(frame_size("video/mp4", b"\0\0\0\x08ftyp"), None);
}

fn ebml(id: &[u8], body: &[u8]) -> Vec<u8> {
    let mut out = id.to_vec();
    out.push(0x80 | body.len() as u8);
    out.extend_from_slice(body);
    out
}

fn webm(width: u16, height: u16) -> Vec<u8> {
    let mut video = ebml(&[0xB0], &width.to_be_bytes());
    video.extend(ebml(&[0xBA], &height.to_be_bytes()));
    let entry = [ebml(&[0xD7], &[1]), ebml(&[0xE0], &video)].concat();
    let tracks = ebml(&[0x16, 0x54, 0xAE, 0x6B], &ebml(&[0xAE], &entry));
    let mut file = ebml(&[0x1A, 0x45, 0xDF, 0xA3], &ebml(&[0x42, 0x82], b"webm"));
    file.extend_from_slice(&[0x18, 0x53, 0x80, 0x67, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF]);
    file.extend(ebml(&[0x15, 0x49, 0xA9, 0x66], &[0; 6]));
    file.extend(tracks);
    file
}

#[test]
fn a_webm_answers_from_its_video_track_under_an_unknown_size_segment() {
    assert_eq!(frame_size("video/webm", &webm(320, 240)), Some((320, 240)));
    assert_eq!(frame_size("video/webm", &webm(0, 240)), None);
    assert_eq!(frame_size("video/webm", &[0x1A, 0x45, 0xDF, 0xA3, 0x80]), None);
}

#[test]
fn pixel_sizes_outside_the_video_element_are_not_read() {
    let stray = [ebml(&[0x1A, 0x45, 0xDF, 0xA3], &[]), ebml(&[0xB0], &[9]), ebml(&[0xBA], &[9])].concat();
    assert_eq!(frame_size("video/webm", &stray), None);
}

#[test]
fn a_gif_answers_from_its_logical_screen() {
    let gif = crate::base64::decode("R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==").unwrap();
    assert_eq!(frame_size("image/gif", &gif), Some((1, 1)));
}

/// Every prefix of each container and every byte of it swapped for a boundary value: the walk
/// never panics or loops, and a size it reports has no zero side.
#[test]
fn a_cut_or_corrupted_container_never_breaks_the_walk() {
    let samples = [
        ("video/mp4", mp4(&[tkhd(0, 0, 0), tkhd(0, 640, 360)])),
        ("video/mp4", mp4(&[tkhd(1, 1920, 1080)])),
        ("video/webm", webm(320, 240)),
    ];
    let mut answered = 0;
    for (media_type, whole) in &samples {
        let mut variants: Vec<Vec<u8>> = (0..=whole.len()).map(|cut| whole[..cut].to_vec()).collect();
        for at in 0..whole.len() {
            for value in [0x00, 0x01, 0x7F, 0x80, 0xFF] {
                let mut bytes = whole.clone();
                bytes[at] = value;
                variants.push(bytes);
            }
        }
        for bytes in &variants {
            if let Some((width, height)) = frame_size(media_type, bytes) {
                assert!(width > 0 && height > 0);
                answered += 1;
            }
        }
    }
    assert!(answered > 100, "most single-byte changes leave the size readable: {answered}");
}
