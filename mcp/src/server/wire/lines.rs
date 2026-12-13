//! The session's input as lines of bytes. A line is bounded, so a client that never sends a
//! newline cannot grow the buffer without end, and its bytes are left to the JSON parser, so
//! text that is not UTF-8 fails its own message and never the read.

use tokio::io::{AsyncBufReadExt, AsyncRead, BufReader};

/// The longest message read: far past any tool call (an inline script is capped at 256 KiB).
pub const MAX_LINE_BYTES: usize = 16 << 20;

/// One line without its newline, or the mark of one that passed the bound and was skipped.
#[derive(Debug, PartialEq, Eq)]
pub enum Line {
    Bytes(Vec<u8>),
    TooLong,
}

pub struct LineReader<R> {
    input: BufReader<R>,
    limit: usize,
    line: Vec<u8>,
    over: bool,
}

impl<R: AsyncRead + Unpin> LineReader<R> {
    pub fn new(input: R, limit: usize) -> Self {
        LineReader { input: BufReader::new(input), limit, line: Vec::new(), over: false }
    }

    /// The next line, `None` once the input ends; an unterminated tail is a line. The part read
    /// so far lives in `self`, so dropping this future between reads loses nothing.
    pub async fn next(&mut self) -> std::io::Result<Option<Line>> {
        loop {
            let chunk = self.input.fill_buf().await?;
            if chunk.is_empty() {
                let pending = self.over || !self.line.is_empty();
                return Ok(pending.then(|| self.take()));
            }
            let end = chunk.iter().position(|byte| *byte == b'\n');
            let part = &chunk[..end.unwrap_or(chunk.len())];
            self.over |= self.line.len() + part.len() > self.limit;
            match self.over {
                true => self.line = Vec::new(),
                false => self.line.extend_from_slice(part),
            }
            let used = part.len() + usize::from(end.is_some());
            self.input.consume(used);
            if end.is_some() {
                return Ok(Some(self.take()));
            }
        }
    }

    fn take(&mut self) -> Line {
        let line = std::mem::take(&mut self.line);
        match std::mem::take(&mut self.over) {
            true => Line::TooLong,
            false => Line::Bytes(line),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    async fn all(input: &[u8], limit: usize) -> Vec<Line> {
        let mut reader = LineReader::new(input, limit);
        let mut lines = Vec::new();
        while let Some(line) = reader.next().await.unwrap() {
            lines.push(line);
        }
        lines
    }

    fn bytes(text: &[u8]) -> Line {
        Line::Bytes(text.to_vec())
    }

    #[tokio::test]
    async fn lines_split_at_newlines_and_an_unterminated_tail_is_a_line() {
        assert_eq!(all(b"ab\n\ncd", 8).await, [bytes(b"ab"), bytes(b""), bytes(b"cd")]);
        assert_eq!(all(b"ab\n", 8).await, [bytes(b"ab")]);
        assert_eq!(all(b"", 8).await, []);
        assert_eq!(all(b"\xff\xfe\nok\n", 8).await, [bytes(b"\xff\xfe"), bytes(b"ok")]);
    }

    #[tokio::test]
    async fn a_line_past_the_bound_is_skipped_whole_and_the_next_one_is_read() {
        assert_eq!(all(b"1234\n12345\nok\n", 4).await, [bytes(b"1234"), Line::TooLong, bytes(b"ok")]);
        assert_eq!(all(b"ok\n123456789", 4).await, [bytes(b"ok"), Line::TooLong]);
        // Longer than the reader's own buffer, so the skip spans several reads.
        let mut long = vec![b'x'; 40_000];
        long.extend_from_slice(b"\nok\n");
        assert_eq!(all(&long, 16).await, [Line::TooLong, bytes(b"ok")]);
    }
}
