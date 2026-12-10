// Data-copy drift guard. The extension ships self-contained (MV3) and never reads ../browser at
// runtime, so the canonical tables in common/config/*.json live here as checked-in copies.
// Nothing at runtime enforces the sync; this manifest does. Two modes:
//   full   — the extension copy equals the canonical table entry-for-entry, in order.
//   subset — every extension entry byte-matches its canonical one; extras declare extensionOnly.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

import { loadAccent } from './helpers/accentSandbox.js';
import { ICONS } from '../src/lib/icons.js';
import { PAGE_SIZES, DEFAULT_PAGE } from '../src/lib/image/cropGeometry.js';
import { VIDEO_FORMATS } from '../src/lib/highlight/filters.js';
import { COMMON_FORMATS } from '../src/lib/highlight/filterUi.js';

const canonical = (rel) => JSON.parse(readFileSync(new URL(rel, import.meta.url), 'utf8'));

// One row per extension data copy: where the extension copy lives, which canonical
// browser JSON pins it, and how strictly.
const MANIFEST = [
  {
    name: 'accents: lib/accent.js ACCENTS ↔ config/accents.json',
    mode: 'full',
    // Sandbox values cross a realm boundary; the JSON round-trip normalizes prototypes.
    extension: () => JSON.parse(JSON.stringify(loadAccent().accent.list)),
    canonical: () => canonical('../../common/config/accents.json'),
  },
  {
    name: 'icons: lib/icons.js ICONS ⊂ config/icons.json',
    mode: 'subset',
    extensionOnly: ['sidebar'],   // an extension-UI glyph with no browser twin
    extension: () => ICONS,
    canonical: () => canonical('../../common/config/icons.json'),
  },
  {
    name: 'page sizes: lib/cropGeometry.js PAGE_SIZES ↔ config/constants.json',
    mode: 'full',
    extension: () => PAGE_SIZES,
    canonical: () => canonical('../../common/config/constants.json').PAGE_SIZES,
  },
  {
    name: 'video filter: lib/filters.js VIDEO_FORMATS ↔ config/mediaTypes.json',
    mode: 'full',
    extension: () => VIDEO_FORMATS,
    canonical: () => canonical('../../common/config/mediaTypes.json').surfaces.extension.videoFilter,
  },
  {
    name: 'format chips: lib/filterUi.js COMMON_FORMATS ↔ config/mediaTypes.json',
    mode: 'full',
    extension: () => COMMON_FORMATS,
    canonical: () => canonical('../../common/config/mediaTypes.json').surfaces.extension.imageFilter,
  },
  {
    name: 'about footer: src/config/about.json ↔ config/about.json',
    mode: 'full',
    extension: () => canonical('../src/config/about.json'),
    canonical: () => canonical('../../common/config/about.json'),
  },
  {
    name: 'providers: src/config/providers.json ↔ config/llm/providers.json',
    mode: 'full',
    extension: () => canonical('../src/config/providers.json'),
    canonical: () => canonical('../../common/config/llm/providers.json'),
  },
  {
    // The motion tuning both copies of cloud.js read (portParity pins the module
    // itself; this pins the numbers it now imports).
    name: 'motion tuning: src/config/motion.json ↔ config/motion.json',
    mode: 'full',
    extension: () => canonical('../src/config/motion.json'),
    canonical: () => canonical('../../common/config/motion.json'),
  },
  {
    name: 'webcore pixel icons: lib/webcore/iconsWebcore.json ↔ config/iconsWebcore.json',
    mode: 'full',
    extension: () => canonical('../src/lib/webcore/iconsWebcore.json'),
    canonical: () => canonical('../../common/config/iconsWebcore.json'),
  },
  {
    name: 'logo shows: lib/logo/logoStage.json ↔ config/logoStage.json',
    mode: 'full',
    extension: () => canonical('../src/lib/logo/logoStage.json'),
    canonical: () => canonical('../../common/config/logoStage.json'),
  },
  {
    name: 'aqua logo art: lib/aqua/svgArt.json ↔ config/svgArt.json',
    mode: 'full',
    extension: () => canonical('../src/lib/aqua/svgArt.json'),
    canonical: () => canonical('../../common/config/svgArt.json'),
  },
  { name: 'aqua table: lib/aqua/aqua.json ↔ config/aqua.json', mode: 'full',
    extension: () => canonical('../src/lib/aqua/aqua.json'), canonical: () => canonical('../../common/config/aqua.json') },
  { name: 'retrowave table: lib/retrowave/retrowave.json ↔ config/retrowave.json', mode: 'full',
    extension: () => canonical('../src/lib/retrowave/retrowave.json'), canonical: () => canonical('../../common/config/retrowave.json') },
  {
    name: 'aqua glossy icons: lib/aqua/iconsAqua.json ↔ config/iconsAqua.json',
    mode: 'full',
    extension: () => canonical('../src/lib/aqua/iconsAqua.json'),
    canonical: () => canonical('../../common/config/iconsAqua.json'),
  },
  { name: 'vice table: lib/vice/vice.json ↔ config/vice.json', mode: 'full',
    extension: () => canonical('../src/lib/vice/vice.json'), canonical: () => canonical('../../common/config/vice.json') },
  { name: 'vice weapon-card icons: lib/vice/iconsVice.json ↔ config/iconsVice.json', mode: 'full',
    extension: () => canonical('../src/lib/vice/iconsVice.json'),
    canonical: () => canonical('../../common/config/iconsVice.json') },
  { name: 'destiny table: lib/destiny/destiny.json ↔ config/destiny.json', mode: 'full',
    extension: () => canonical('../src/lib/destiny/destiny.json'), canonical: () => canonical('../../common/config/destiny.json') },
  { name: 'creed table: lib/creed/creed.json ↔ config/creed.json', mode: 'full',
    extension: () => canonical('../src/lib/creed/creed.json'), canonical: () => canonical('../../common/config/creed.json') },
  { name: 'playstencil table: lib/playstencil/playstencil.json ↔ config/playstencil.json', mode: 'full',
    extension: () => canonical('../src/lib/playstencil/playstencil.json'), canonical: () => canonical('../../common/config/playstencil.json') },
  { name: 'feelstencil table: lib/feelstencil/feelstencil.json ↔ config/feelstencil.json', mode: 'full',
    extension: () => canonical('../src/lib/feelstencil/feelstencil.json'), canonical: () => canonical('../../common/config/feelstencil.json') },
  {
    name: 'op registry: src/config/opRegistry.json ↔ config/llm/opRegistry.json',
    mode: 'full',
    extension: () => canonical('../src/config/opRegistry.json'),
    canonical: () => canonical('../../common/config/llm/opRegistry.json'),
  },
  {
    name: 'SSRF address table: lib/connection/blockedRanges.json ↔ config/net/blockedRanges.json',
    mode: 'full',
    extension: () => canonical('../src/lib/connection/blockedRanges.json'),
    canonical: () => canonical('../../common/config/net/blockedRanges.json'),
  },
  {
    name: 'system prompt: src/config/systemPrompt.json ↔ config/llm/systemPrompt.json extension keys',
    mode: 'full',
    extension: () => canonical('../src/config/systemPrompt.json'),
    canonical: () => {
      const { extensionHead, extensionTail } = canonical('../../common/config/llm/systemPrompt.json');
      return { extensionHead, extensionTail };
    },
  },
  {
    // The gesture timings tip/popover.js reads, and the fetch, paging and launch caps of the net and launch ports.
    name: 'popover timings and net caps: config/constants.json ↔ config/constants.json POPOVER, NETWORK, LAUNCH',
    mode: 'full',
    extension: () => canonical('../src/config/constants.json'),
    canonical: () => {
      const { POPOVER, NETWORK, LAUNCH } = canonical('../../common/config/constants.json');
      return { POPOVER, NETWORK, LAUNCH };
    },
  },
];

for (const { name, mode, extension, canonical: canon, extensionOnly = [] } of MANIFEST) {
  test(`${name} (${mode})`, () => {
    const ext = extension();
    const ref = canon();
    if (mode === 'full') {
      assert.deepEqual(ext, ref, `${name} drifted from the canonical JSON`);
      // deepEqual ignores key order, but canonical order is part of the contract
      // (it drives selector/option ordering on every surface).
      if (!Array.isArray(ref))
        assert.deepEqual(Object.keys(ext), Object.keys(ref), `${name}: order drifted`);
    } else {
      for (const [key, value] of Object.entries(ext)) {
        if (extensionOnly.includes(key)) {
          assert.equal(key in ref, false,
            `"${key}" is declared extension-only but now exists canonically — sync or rename it`);
          continue;
        }
        assert.ok(key in ref, `"${key}" is not in the canonical table — declare it extensionOnly?`);
        assert.equal(value, ref[key], `"${key}" drifted from its canonical entry`);
      }
    }
  });
}

// The scalar riding along with PAGE_SIZES: the crop dialog's default format name.
test('DEFAULT_PAGE matches the canonical default format', () => {
  assert.equal(DEFAULT_PAGE,
    canonical('../../common/config/constants.json').DEFAULT_PAGE.size);
});

// These copies live in modules that ship as classic scripts or big content scripts, so they
// cannot be imported here; the drift guard reads the file instead.
const source = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');

test('the SSRF address table copy is byte-identical to its original', () => {
  assert.equal(source('../src/lib/connection/blockedRanges.json'),
    source('../../common/config/net/blockedRanges.json'));
});

test('the about footer copy is byte-identical to its original', () => {
  assert.equal(source('../src/config/about.json'), source('../../common/config/about.json'));
});

test('every stencil:* literal in src/ is a channel from config/events.json', () => {
  const channels = new Set(Object.values(canonical('../../common/config/events.json')));
  const files = ['../src/content/editorBridge.js', '../src/lib/accent/accent.js', '../src/options/options.js'];
  const found = new Set();
  for (const rel of files)
    for (const m of source(rel).matchAll(/['"`](stencil:[a-z-]+)['"`]/g)) {
      assert.ok(channels.has(m[1]), `${rel}: "${m[1]}" is not in the canonical events.json`);
      found.add(m[1]);
    }
  // The cross-surface pair the editor bridge exists for must still be wired on this side.
  const bridge = source('../src/content/editorBridge.js');
  for (const key of ['switchToSource', 'registryChanged'])
    assert.ok(bridge.includes(canonical('../../common/config/events.json')[key]),
      `editorBridge lost ${key}`);
  assert.ok(found.size >= 3);
});

test('pageApiMain VIDEO_FMTS matches config/mediaTypes.json surfaces.extension.videoScan', () => {
  const src = source('../src/content/pageApiMain.js');
  const list = /const VIDEO_FMTS = new Set\(\[([^\]]*)\]\)/.exec(src)[1]
    .split(',').map((s) => s.trim().replace(/^'|'$/g, '')).filter(Boolean);
  assert.deepEqual(list, canonical('../../common/config/mediaTypes.json').surfaces.extension.videoScan);
});

test('both format normalizers apply exactly the canonical rewrites, in order', () => {
  const rules = Object.entries(canonical('../../common/config/mediaTypes.json').normalize);
  const chain = rules.map(([from, to]) => `.replace('${from}', '${to}')`).join('');
  for (const rel of ['../src/lib/highlight/filters.js', '../src/content/pageApiMedia.js'])
    assert.ok(source(rel).includes(`ext.toLowerCase()${chain}`), `${rel} drifted from mediaTypes.normalize`);
});

// Loose values the extension spells as literals, each pinned to its shared constant.
test('the default editor URL and the hand-off cap are the shared constants', async () => {
  const constants = JSON.parse(readFileSync(new URL('../../common/config/constants.json', import.meta.url), 'utf8'));
  const { DEFAULT_EDITOR_URL } = await import('../src/lib/prefs/settings.js');
  assert.equal(DEFAULT_EDITOR_URL, constants.NETWORK.appUrl);
  const launch = readFileSync(new URL('../src/lib/menu/editorLaunch.js', import.meta.url), 'utf8');
  assert.equal(Number(/const MAX_PAYLOAD = ([0-9_]+);/.exec(launch)[1].replaceAll('_', '')), constants.LAUNCH.fragmentMaxChars);
});
