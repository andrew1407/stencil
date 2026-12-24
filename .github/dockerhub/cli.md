<p align="center">
  <a href="https://github.com/andrew1407/stencil"><img src="https://raw.githubusercontent.com/andrew1407/stencil/v1.1.0/vscode-extension/icon.png" width="112" alt="Stencil"></a>
</p>
<h1 align="center">Stencil — CLI</h1>
<p align="center">
  Headless image editing from the terminal: crop, rotate, filter, draw a layout, grab a video frame,<br>
  run <code>.stc</code> scripts over whole folders — the same C++ core as every Stencil editor.
</p>
<p align="center">
  <a href="https://hub.docker.com/r/andrew1407/stencil-cli/tags"><img src="https://img.shields.io/docker/v/andrew1407/stencil-cli?sort=semver&logo=docker&label=version" alt="version"></a>
  <img src="https://img.shields.io/docker/image-size/andrew1407/stencil-cli?sort=semver&label=size" alt="image size">
  <a href="https://github.com/andrew1407/stencil/blob/main/LICENSE"><img src="https://img.shields.io/badge/license-Apache--2.0-blue" alt="Apache-2.0"></a>
</p>

![Crop, filter, rotate and undo typed in the CLI console, then the result saved](https://raw.githubusercontent.com/andrew1407/stencil/v1.1.0/usecases/docs/cli/img/term-session.gif)

## Quick start

The image's entrypoint is `stencil`, run as a non-root user from `/work`. Mount the folder you work
in there, as your own user so the files it writes are yours:

```sh
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/work" andrew1407/stencil-cli \
  -i photo.jpg -c "x1=10% x2=90% y1=10% y2=90%" -r 1 --filter sepia out.png
```

```sh
alias stencil='docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/work" andrew1407/stencil-cli'

stencil --blank b5 pink page.png                  # a blank ISO page
stencil -i clip.mp4 -f 24 frame.png               # a video frame (ffmpeg is in the image)
stencil --script shots.stc                        # a .stc script; its @source can name a folder
stencil -i https://example.com/pic.png --probe    # size, format and alpha, read from the header
stencil --help
```

The interactive console needs a terminal: `docker run --rm -it --user "$(id -u):$(id -g)" -v "$PWD:/work"
andrew1407/stencil-cli --console` (or `--console-full-screen`).

## What it does

- **One-shot edits** — a file, an `http(s)` URL, a video frame or a blank page in; crop in `px`,
  `cm`, `mm`, `in` or `%`, flip, rotate, tilt by any angle, fit it to a page, draw a layout, filter,
  thumbnail; PNG, JPEG, BMP, TGA or a `.stencil` project out.
- **Scripts** — `--script`, `--script-check`, `--script-plan`, and `--script-emit` to rewrite a
  `.stc` as JavaScript or Python.
- **Scraping** — `--source-site <url>` downloads a page's images and videos, filtered by kind,
  format, name and size.
- **Servers** — fetch, edit and publish projects on a
  [Stencil server](https://hub.docker.com/r/andrew1407/stencil-server).
- **AI assistant** — `--prompt "make it sepia and crop 10%"` with the model set by `STENCIL_LLM_*`.

## Environment

| Variable | Meaning |
|---|---|
| `STENCIL_LLM_PROVIDER`, `STENCIL_LLM_BASE_URL`, `STENCIL_LLM_MODEL`, `STENCIL_LLM_API_KEY` | the assistant's model (`ollama`, `openai-compat`, `anthropic`, `stencil-server`) |
| `STENCIL_SERVER_TOKENS` | `origin=token` pairs for collaboration servers, instead of `--token` |
| `STENCIL_FETCH_STRICT=1` | refuse loopback on every fetch |

Inside a container, `localhost` is the container: point a local model at `host.docker.internal`.

## Third-party software

Video frames come from a minimal static build of [FFmpeg](https://ffmpeg.org) 9.0.2
(LGPL-2.1-or-later), with [dav1d](https://code.videolan.org/videolan/dav1d) 1.5.4 (BSD-2-Clause) for
AV1, holding only the formats Stencil reads. Their licences, the exact unmodified sources and the build
flags are in the image under `/usr/share/licenses`; the build script is
[`common/docker/buildFfmpeg.sh`](https://github.com/andrew1407/stencil/blob/main/common/docker/buildFfmpeg.sh).

The console's direct pairing links, unmodified and statically,
[libdatachannel](https://github.com/paullouisageneau/libdatachannel) 0.24.8 and
[libjuice](https://github.com/paullouisageneau/libjuice) 1.7.5 (both MPL-2.0),
[usrsctp](https://github.com/paullouisageneau/usrsctp) (BSD-3-Clause), [plog](https://github.com/SergiusTheBest/plog)
(MIT) and [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6.8 (Apache-2.0); images are read with
[stb](https://github.com/nothings/stb) (public domain or MIT). Each one's licence, and the exact source
archive it was built from, is under `/usr/share/licenses/<name>/`.

## Tags

| Tag | |
|---|---|
| `1.1.0` | this release |
| `latest` | the newest release |

Every tag is built for **linux/amd64** and **linux/arm64**. Static binaries for macOS, Windows and
Linux are on the [GitHub release](https://github.com/andrew1407/stencil/releases/latest).

## More

- Source and docs — [github.com/andrew1407/stencil](https://github.com/andrew1407/stencil) ·
  [CLI guide](https://github.com/andrew1407/stencil/blob/main/cli/README.md) ·
  [walkthrough](https://github.com/andrew1407/stencil/blob/main/usecases/docs/cli/USECASES.md) ·
  [the `.stc` language](https://github.com/andrew1407/stencil/blob/main/contracts/stc/stc-contract.md) ·
  [changelog](https://github.com/andrew1407/stencil/blob/main/cli/CHANGELOG.md)
- The other images — [browser](https://hub.docker.com/r/andrew1407/stencil-browser) ·
  [mcp](https://hub.docker.com/r/andrew1407/stencil-mcp) ·
  [server](https://hub.docker.com/r/andrew1407/stencil-server) ·
  [bot](https://hub.docker.com/r/andrew1407/stencil-bot)
