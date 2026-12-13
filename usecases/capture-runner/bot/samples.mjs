// The files the upload shots send, written fresh under the scratch dir on every run so nothing
// binary is committed: a .stc script, a .json layout, a .stencil project the CLI writes from the
// picture and that layout, and the short clip lib/sampleMedia.mjs makes.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { repoPath, scratchDir } from '../lib/paths.mjs';
import { sampleVideo } from '../lib/sampleMedia.mjs';

// The cat's left ear and jaw after the 8% crop, in the cropped picture's pixels.
const SCRIPT = [
  '# Mark the left ear and the jaw, and warm it up',
  '@crop 8%',
  '@filter sepia',
  '@use line #facc15, 4px, solid',
  '@line (223, 196) (253, 16) (343, 121)',
  '@use line #4ade80, 3px, dashed',
  '@line (173, 306) (239, 441) (403, 486) (567, 441) (633, 306)',
].join('\n');

// Pixels of the 960x679 cat (config/siamese.svg): its left ear and its jaw, as the showcase draws them.
const LAYOUT = Object.freeze({
  imageWidth: 960,
  imageHeight: 679,
  lines: [
    { points: [{ x: 300, y: 250 }, { x: 330, y: 70 }, { x: 420, y: 175 }], color: '#facc15', thickness: 4, style: 'solid' },
    { points: [{ x: 250, y: 360 }, { x: 316, y: 495 }, { x: 480, y: 540 }, { x: 644, y: 495 }, { x: 710, y: 360 }],
      color: '#4ade80', thickness: 3, style: 'dashed' },
  ],
});

const CLI = repoPath('cli', 'zig-out', 'bin', process.platform === 'win32' ? 'stencil.exe' : 'stencil');

export function makeSamples(picture) {
  const dir = scratchDir('bot-samples');
  const script = path.join(dir, 'frame-and-warm.stc');
  fs.writeFileSync(script, `${SCRIPT}\n`);
  const layout = path.join(dir, 'cat-marks.json');
  fs.writeFileSync(layout, `${JSON.stringify(LAYOUT, null, 2)}\n`);
  const project = path.join(dir, 'Siamese study.stencil');
  execFileSync(CLI, ['-i', picture, '--layout', layout, '--filter', 'bw', project], { stdio: 'ignore' });
  return { script, layout, project, video: sampleVideo().file };
}
