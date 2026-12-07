//! Named temp files and directories that delete themselves on drop: an inline layout or
//! script the CLI opens by path, a preview render, an edge-map scratch directory. Created
//! exclusively (never over an existing name), owner-only (0600 files, 0700 directories).

use std::fs::{self, File, OpenOptions};
use std::hash::{BuildHasher, Hasher, RandomState};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

const NAME_CHARS: &[u8; 36] = b"abcdefghijklmnopqrstuvwxyz0123456789";
const ATTEMPTS: u32 = 64;

/// A file `<prefix><6 random chars><suffix>` in the system temp directory.
pub fn tempfile(prefix: &str, suffix: &str) -> io::Result<NamedTempFile> {
    tempfile_in(std::env::temp_dir(), prefix, suffix)
}

pub fn tempfile_in(dir: impl AsRef<Path>, prefix: &str, suffix: &str) -> io::Result<NamedTempFile> {
    create(dir.as_ref(), prefix, suffix, |path| {
        let mut options = OpenOptions::new();
        options.read(true).write(true).create_new(true);
        #[cfg(unix)]
        std::os::unix::fs::OpenOptionsExt::mode(&mut options, 0o600);
        Ok(NamedTempFile { file: options.open(path)?, path: path.to_path_buf() })
    })
}

/// A directory `.tmp<6 random chars>` in the system temp directory.
pub fn tempdir() -> io::Result<TempDir> {
    tempdir_in(std::env::temp_dir(), ".tmp")
}

pub fn tempdir_in(dir: impl AsRef<Path>, prefix: &str) -> io::Result<TempDir> {
    create(dir.as_ref(), prefix, "", |path| {
        let mut builder = fs::DirBuilder::new();
        #[cfg(unix)]
        std::os::unix::fs::DirBuilderExt::mode(&mut builder, 0o700);
        builder.create(path)?;
        Ok(TempDir { path: Some(path.to_path_buf()) })
    })
}

/// Tries fresh names until `make` creates one that was not there.
fn create<T>(
    dir: &Path,
    prefix: &str,
    suffix: &str,
    make: impl Fn(&Path) -> io::Result<T>,
) -> io::Result<T> {
    for _ in 0..ATTEMPTS {
        match make(&dir.join(format!("{prefix}{}{suffix}", random_chars()))) {
            Err(e) if e.kind() == io::ErrorKind::AlreadyExists => continue,
            other => return other,
        }
    }
    Err(io::Error::new(io::ErrorKind::AlreadyExists, "too many temp names taken"))
}

/// Six characters from a per-process random hash seed, the clock and a call counter.
fn random_chars() -> String {
    static CALLS: AtomicU64 = AtomicU64::new(0);
    let mut hasher = RandomState::new().build_hasher();
    hasher.write_u64(CALLS.fetch_add(1, Ordering::Relaxed));
    hasher.write_u32(std::process::id());
    if let Ok(now) = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH) {
        hasher.write_u128(now.as_nanos());
    }
    let mut n = hasher.finish();
    (0..6)
        .map(|_| {
            let c = NAME_CHARS[(n % 36) as usize];
            n /= 36;
            char::from(c)
        })
        .collect()
}

/// A temp file open for writing; removed on drop.
pub struct NamedTempFile {
    file: File,
    path: PathBuf,
}

impl NamedTempFile {
    pub fn path(&self) -> &Path {
        &self.path
    }
}

impl Write for NamedTempFile {
    fn write(&mut self, buf: &[u8]) -> io::Result<usize> {
        self.file.write(buf)
    }

    fn flush(&mut self) -> io::Result<()> {
        self.file.flush()
    }
}

impl Drop for NamedTempFile {
    fn drop(&mut self) {
        let _ = fs::remove_file(&self.path);
    }
}

/// A temp directory removed with everything in it on drop, unless `keep` took it.
pub struct TempDir {
    path: Option<PathBuf>,
}

impl TempDir {
    pub fn path(&self) -> &Path {
        self.path.as_deref().expect("a TempDir's path lives until keep or drop")
    }

    /// Hands the directory over: it stays on disk after this.
    pub fn keep(mut self) -> PathBuf {
        self.path.take().expect("a TempDir's path lives until keep or drop")
    }
}

impl Drop for TempDir {
    fn drop(&mut self) {
        if let Some(path) = self.path.take() {
            let _ = fs::remove_dir_all(path);
        }
    }
}
