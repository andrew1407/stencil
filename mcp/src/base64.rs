//! Standard padded base64 (RFC 4648 §4): every image a tool result, a launch URL or an LLM
//! request carries, and every reply picture read back. Decoding tolerates non-zero trailing
//! bits, as the browser's `atob` does.

use std::fmt;

const ALPHABET: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Input that is not canonical padded base64: a stray byte, a misplaced `=`, a bad length.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DecodeError;

impl fmt::Display for DecodeError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str("invalid base64")
    }
}

impl std::error::Error for DecodeError {}

pub fn encode(bytes: impl AsRef<[u8]>) -> String {
    let bytes = bytes.as_ref();
    let mut out = String::with_capacity(bytes.len().div_ceil(3) * 4);
    for chunk in bytes.chunks(3) {
        let n = chunk.iter().enumerate().fold(0u32, |n, (i, b)| n | u32::from(*b) << (16 - 8 * i));
        for i in 0..4 {
            let c = if i <= chunk.len() { ALPHABET[(n >> (18 - 6 * i) & 63) as usize] } else { b'=' };
            out.push(char::from(c));
        }
    }
    out
}

fn value(c: u8) -> Option<u32> {
    match c {
        b'A'..=b'Z' => Some(u32::from(c - b'A')),
        b'a'..=b'z' => Some(u32::from(c - b'a') + 26),
        b'0'..=b'9' => Some(u32::from(c - b'0') + 52),
        b'+' => Some(62),
        b'/' => Some(63),
        _ => None,
    }
}

pub fn decode(text: impl AsRef<[u8]>) -> Result<Vec<u8>, DecodeError> {
    let text = text.as_ref();
    if !text.len().is_multiple_of(4) {
        return Err(DecodeError);
    }
    let mut out = Vec::with_capacity(text.len() / 4 * 3);
    let quads = text.len() / 4;
    for (q, quad) in text.chunks(4).enumerate() {
        let pad = quad.iter().rev().take_while(|c| **c == b'=').count();
        if pad > 2 || (pad > 0 && q + 1 != quads) {
            return Err(DecodeError);
        }
        let mut n = 0u32;
        for (i, c) in quad[..4 - pad].iter().enumerate() {
            n |= value(*c).ok_or(DecodeError)? << (18 - 6 * i);
        }
        out.extend_from_slice(&n.to_be_bytes()[1..4 - pad]);
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    const RFC_VECTORS: [(&str, &str); 7] = [
        ("", ""),
        ("f", "Zg=="),
        ("fo", "Zm8="),
        ("foo", "Zm9v"),
        ("foob", "Zm9vYg=="),
        ("fooba", "Zm9vYmE="),
        ("foobar", "Zm9vYmFy"),
    ];

    #[test]
    fn the_rfc_4648_vectors_round_trip() {
        for (plain, coded) in RFC_VECTORS {
            assert_eq!(encode(plain.as_bytes()), coded);
            assert_eq!(decode(coded).unwrap(), plain.as_bytes());
        }
    }

    #[test]
    fn every_byte_value_round_trips() {
        let bytes: Vec<u8> = (0..=255).chain((0..=255).rev()).collect();
        for len in 0..bytes.len() {
            assert_eq!(decode(encode(&bytes[..len])).unwrap(), &bytes[..len]);
        }
    }

    #[test]
    fn trailing_bits_are_tolerated_as_atob_does() {
        assert_eq!(decode("Zh==").unwrap(), b"f");
        assert_eq!(decode("Zm9=").unwrap(), b"fo");
    }

    /// Every string of up to five characters over the alphabet's edges, `=` and strays, then
    /// pairs of the four-character ones: decoding never panics, accepts exactly the canonical
    /// shape, and what it accepts encodes back to text that decodes the same.
    #[test]
    fn every_short_input_is_refused_or_round_trips() {
        const CHARS: &[u8] = b"AZaz09+/=-\n ";
        let canonical = |text: &[u8]| {
            let data = |c: &u8| value(*c).is_some();
            let Some((body, last)) = text.split_last_chunk::<4>() else { return text.is_empty() };
            let padded = match last {
                [a, b, b'=', b'='] => data(a) && data(b),
                [a, b, c, b'='] => data(a) && data(b) && data(c),
                _ => last.iter().all(data),
            };
            text.len() % 4 == 0 && body.iter().all(data) && padded
        };
        let mut inputs: Vec<Vec<u8>> = vec![Vec::new()];
        for longest in 0..5 {
            let grown: Vec<Vec<u8>> = inputs
                .iter()
                .filter(|input| input.len() == longest)
                .flat_map(|input| CHARS.iter().map(move |c| [input.as_slice(), &[*c][..]].concat()))
                .collect();
            inputs.extend(grown);
        }
        let quads: Vec<Vec<u8>> = inputs.iter().filter(|i| i.len() == 4).step_by(97).cloned().collect();
        inputs.extend(quads.iter().flat_map(|a| quads.iter().map(move |b| [a.as_slice(), b].concat())));
        assert!(inputs.iter().filter(|input| canonical(input)).count() > 1000, "the sweep reaches valid text");
        for input in &inputs {
            let shown = String::from_utf8_lossy(input);
            match decode(input) {
                Ok(bytes) => {
                    assert!(canonical(input), "{shown:?} was accepted");
                    assert_eq!(decode(encode(&bytes)).unwrap(), bytes, "{shown:?}");
                }
                Err(DecodeError) => assert!(!canonical(input), "{shown:?} was refused"),
            }
        }
    }

    #[test]
    fn malformed_input_is_refused() {
        for bad in ["Zg", "Zg=", "Z===", "====", "Zg==Zg==", "Zm9v\n", "Zm-v", "Zm_v", "Zm 9v", "=Zm9"] {
            assert_eq!(decode(bad), Err(DecodeError), "{bad:?}");
        }
    }
}
