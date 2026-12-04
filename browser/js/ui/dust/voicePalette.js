// The voice visuals' colours (voiceDust.js and its Neon and Sliding painters): CSS colours parsed to RGB, and
// the ink → accent ramp the motes, splashes and wave are painted from, re-read from the theme on demand.

// 'rgb(r, g, b)' / 'rgba(…)' / '#rrggbb' → [r, g, b]; anything else → null.
export const parseRgb = (str) => {
  const s = String(str || '').trim();
  let m = s.match(/^rgba?\(\s*([\d.]+)[,\s]+([\d.]+)[,\s]+([\d.]+)/i);
  if (m) return [Number(m[1]), Number(m[2]), Number(m[3])];
  m = s.match(/^#([0-9a-f]{6})$/i);
  if (m) return [0, 2, 4].map((i) => parseInt(m[1].slice(i, i + 2), 16));
  return null;
};
export const mixRgb = (a, b, t) => a.map((v, i) => Math.round(v + (b[i] - v) * t));
// Evenly spaced tints from the ink to the accent; the accent alone when a colour won't parse.
export const dustPalette = (ink, accent, stops = 6) => {
  const a = parseRgb(accent), i = parseRgb(ink);
  if (!a) return [String(accent || '#7c3aed')];
  if (!i) return [`rgb(${a.join(', ')})`];
  return Array.from({ length: stops }, (_, k) => `rgb(${mixRgb(i, a, k / (stops - 1)).join(', ')})`);
};

// Canvas fills take no var(), so a hidden probe span is painted with each variable and read back.
let probe = null;
export const themePalette = (stops) => {
  if (!probe) {
    probe = document.createElement('span');
    probe.style.cssText = 'position:fixed;left:-9999px;top:-9999px;width:0;height:0;pointer-events:none';
    document.body.appendChild(probe);
  }
  probe.style.color = 'var(--accent)';
  const accent = getComputedStyle(probe).color;
  probe.style.color = 'var(--text-main)';
  const ink = getComputedStyle(probe).color;
  return dustPalette(ink, accent, stops);
};

// What a frame paints from, resolved once per palette: the accent stop and its triple (null when it is no rgb()),
// the ring's light stop and that stop at zero alpha.
export const paletteTones = (palette) => {
  const accent = palette[palette.length - 1], light = palette[Math.min(3, palette.length - 1)];
  const clear = light.startsWith('rgb(') ? light.replace('rgb(', 'rgba(').replace(')', ', 0)') : 'transparent';
  return { accent, rgb: parseRgb(accent), light, clear };
};
