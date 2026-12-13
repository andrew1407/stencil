// The clip the video shots open, made here with ffmpeg rather than committed so no binary rides
// in git. testsrc2 carries a moving ball and a running timecode, so a picked FRAME reads as one
// moment of a clip. Written under a NEUTRAL root, not the scratch dir: the desktop dialog shows
// the chosen file's full path, and the scratch dir sits inside the checkout.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

// Small enough that the preview leaves the scrub bar and the Frame row above the fold.
export const CLIP = Object.freeze({ seconds: 4, fps: 12, size: '480x270', name: 'sample.mp4' });

const ROOTS = Object.freeze({ win32: 'C:\\Temp\\stencil-capture', default: '/tmp/stencil-capture' });

// Returns { dir, file, name }; the directory is what the media server serves.
export function sampleVideo(spec = CLIP) {
  const dir = path.join(ROOTS[os.platform()] || ROOTS.default, 'media');
  fs.mkdirSync(dir, { recursive: true });
  const file = path.join(dir, spec.name);
  // H.264 in MP4 with yuv420p: the one encoding Chromium and Qt Multimedia both open.
  execFileSync('ffmpeg', ['-y', '-hide_banner', '-loglevel', 'error',
    '-f', 'lavfi', '-i', `testsrc2=size=${spec.size}:rate=${spec.fps}:duration=${spec.seconds}`,
    '-pix_fmt', 'yuv420p', '-c:v', 'libx264', '-preset', 'veryfast', file]);
  if (!fs.existsSync(file)) throw new Error(`ffmpeg wrote no clip at ${file}`);
  return { dir, file, name: spec.name };
}

// The picture the edit-draw clips trace, config/siamese.svg, rendered to a PNG at its own size by
// Chromium (Qt and the browser then open the same pixels). `portrait` renders the 679x960 window the
// SVG's data-portrait names instead. Written beside the clip, under the neutral root.
export async function samplePicture(name = 'siamese', { portrait = false } = {}) {
  const { chromium } = await import('./playwright.mjs');
  const { CONFIG_DIR } = await import('./paths.mjs');
  let svg = fs.readFileSync(path.join(CONFIG_DIR, `${name}.svg`), 'utf8');
  if (portrait) {
    const box = /data-portrait="([^"]+)"/.exec(svg)[1];
    const [, , w, h] = box.split(' ');
    svg = svg.replace(/width="\d+" height="\d+" viewBox="[^"]+"/, `width="${w}" height="${h}" viewBox="${box}"`);
  }
  const [, width, height] = /width="(\d+)" height="(\d+)"/.exec(svg).map(Number);
  const dir = path.join(ROOTS[os.platform()] || ROOTS.default, 'media');
  fs.mkdirSync(dir, { recursive: true });
  const file = path.join(dir, `${name}${portrait ? '-portrait' : ''}.png`);
  const browser = await chromium.launch();
  try {
    const page = await browser.newPage({ viewport: { width, height }, deviceScaleFactor: 1 });
    await page.setContent(`<body style="margin:0">${svg}</body>`);
    await page.locator('svg').screenshot({ path: file });
  } finally { await browser.close(); }
  return { file, width, height };
}
