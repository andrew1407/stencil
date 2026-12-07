# Third-party notices

Stencil is licensed under the Apache License 2.0 ([`LICENSE`](LICENSE)). The binaries and images
built from this repository also contain the third-party code below, under its own licence. Each
licence's full text ships in that project's source at the pinned version; this file names what is
inside which artifact.

Test frameworks and dev-only tools (Doctest, xunit, Playwright, vite, `@vscode/vsce`) never ship
and are not listed. The browser app, the Chrome extension, the VS Code extension and pystencil ship
no third-party code.

## cli — the `stencil` binary (`cli/build.zig.zon`)

| Component | Version | Licence |
|---|---|---|
| [stb_image, stb_image_write](https://github.com/nothings/stb) | commit `31c1ad3` | MIT or Unlicense (public domain), at the user's choice |
| [libdatachannel](https://github.com/paullouisageneau/libdatachannel) | v0.24.8 | MPL-2.0 |
| [libjuice](https://github.com/paullouisageneau/libjuice) | v1.7.5 | MPL-2.0 |
| [usrsctp](https://github.com/sctplab/usrsctp) | the commit libdatachannel v0.24.8 pins | BSD-3-Clause |
| [plog](https://github.com/SergiusTheBest/plog) | the commit libdatachannel v0.24.8 pins | MIT |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | 3.6.8 | Apache-2.0 or GPL-2.0-or-later; Stencil takes it under Apache-2.0 |

The last five are linked only into builds with direct pairing on (the default off Windows;
`-Dpair=false` leaves them out). MPL-2.0 is file-level copyleft: the source of those files, as
used, is the pinned upstream tarball, unmodified.

## desktop — the Qt app (`desktop/CMakeLists.txt`, `desktop/cmake/StencilPairRadios.cmake`)

| Component | Version | Licence |
|---|---|---|
| [Qt 6](https://www.qt.io/) — Widgets, Network, Multimedia, Svg | 6.12 or newer | LGPL-3.0 (open-source edition) |
| libdatachannel, libjuice, usrsctp, plog, Mbed TLS | as for the cli above | as for the cli above |

Qt is linked dynamically, so the LGPL's relinking terms are met by its shared libraries shipping
beside the app, replaceable by the user. The pairing libraries are linked only with
`STENCIL_PAIR_WEBRTC` on.

## server — `stencil-server` (`server/go.mod`)

| Component | Licence |
|---|---|
| [github.com/jackc/pgx/v5](https://github.com/jackc/pgx) | MIT |
| [github.com/coder/websocket](https://github.com/coder/websocket) | ISC |
| [github.com/jackc/puddle/v2](https://github.com/jackc/puddle) | MIT |
| [github.com/jackc/pgpassfile](https://github.com/jackc/pgpassfile), [pgservicefile](https://github.com/jackc/pgservicefile) | MIT |
| [golang.org/x/text](https://pkg.go.dev/golang.org/x/text), [golang.org/x/sync](https://pkg.go.dev/golang.org/x/sync) | BSD-3-Clause |
| The Go standard library and runtime | BSD-3-Clause |

## mcp — `stencil-mcp` (`mcp/Cargo.lock`)

| Component | Licence |
|---|---|
| tokio, tokio-macros, mio, bytes | MIT |
| serde, serde_core, serde_derive, serde_json, itoa, zmij | MIT or Apache-2.0 (zmij: MIT) |
| schemars, dyn-clone, ref-cast | MIT or Apache-2.0 (schemars: MIT) |
| libc, errno, signal-hook-registry, pin-project-lite, windows-sys, windows-link, wasi | MIT or Apache-2.0 |
| memchr | MIT or Unlicense |
| syn, quote, proc-macro2, unicode-ident, schemars_derive, serde_derive_internals, ref-cast-impl (build-time macros, not in the binary) | MIT or Apache-2.0; unicode-ident also Unicode-3.0 |
| The Rust standard library | MIT or Apache-2.0 |

## bot — the Telegram bot (`bot/src/`)

| Component | Licence |
|---|---|
| [Microsoft.Extensions](https://github.com/dotnet/runtime) Hosting, DependencyInjection, Logging, Logging.Console, Logging.Configuration, Logging.Debug, Logging.EventLog, Logging.EventSource, Configuration, Configuration.Binder, Configuration.CommandLine, Configuration.EnvironmentVariables, Configuration.FileExtensions, Configuration.Json, Configuration.UserSecrets, Options.ConfigurationExtensions, Diagnostics, FileProviders.Physical, FileSystemGlobbing | MIT |
| [System.Diagnostics.EventLog](https://github.com/dotnet/runtime) | MIT |
| The [.NET runtime](https://github.com/dotnet/runtime) | MIT |

## Docker images

The `cli`, `mcp` and `bot` images also carry a static [FFmpeg](https://ffmpeg.org/) with
[dav1d](https://code.videolan.org/videolan/dav1d), built by `common/docker/buildFfmpeg.sh` with
LGPL-only options (LGPL-2.1-or-later and BSD-2-Clause). Their licence texts, exact sources and build
flags are installed in the image under `/usr/share/licenses/`. Each image's base OS packages are
under their distribution's licences.
