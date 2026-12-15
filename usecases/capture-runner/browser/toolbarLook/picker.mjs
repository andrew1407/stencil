// Chrome's colour picker, drawn in the page for the clips: Chrome paints its own outside the page, where no
// screencast reaches. Laid out as Chrome's (a saturation/value field, the eyedropper, a swatch, the hue bar, the
// HEX box), it answers the real mouse and writes each colour into `input` as Chrome's own does, one `input` a move.
import { settle } from '../../lib/waits.mjs';

// Runs in the page: the picker under `anchor` (a DOMRect's numbers) in the window `hostId`, opened at `input`'s value.
const drawPicker = ([inputId, anchor, hostId]) => {
  const input = document.getElementById(inputId);
  const dark = matchMedia('(prefers-color-scheme: dark)').matches;
  const hsv = (hex) => {
    const [r, g, b] = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255);
    const max = Math.max(r, g, b), d = max - Math.min(r, g, b);
    const h = !d ? 0 : max === r ? ((g - b) / d + 6) % 6 : max === g ? (b - r) / d + 2 : (r - g) / d + 4;
    return { h: h * 60, s: max ? d / max : 0, v: max };
  };
  const hexOf = ({ h, s, v }) => `#${[5, 3, 1].map((n) => {
    const k = (n + h / 60) % 6;
    return Math.round(255 * (v - v * s * Math.max(0, Math.min(k, 4 - k, 1)))).toString(16).padStart(2, '0');
  }).join('')}`;
  const ink = dark ? { bg: '#292a2d', line: '#5f6368', text: '#e8eaed' } : { bg: '#ffffff', line: '#dadce0', text: '#202124' };
  const W = 232, H = 128;
  const el = document.createElement('div');
  el.id = 'docs-color-picker';
  el.style.cssText = `position:fixed;z-index:2147483646;left:${Math.round(anchor.x)}px;top:${Math.round(anchor.y + anchor.height + 4)}px;`
    + `width:${W}px;background:${ink.bg};border-radius:4px;box-shadow:0 2px 6px rgba(0,0,0,.4);font:12px system-ui,sans-serif;color:${ink.text};overflow:hidden`;
  const knob = 'position:absolute;width:12px;height:12px;margin:-8px 0 0 -8px;border:2px solid #fff;border-radius:50%;box-shadow:0 0 2px rgba(0,0,0,.6)';
  el.innerHTML = `<div data-part="field" style="position:relative;height:${H}px;cursor:crosshair"><span data-part="dot" style="${knob}"></span></div>
    <div style="display:flex;align-items:center;gap:12px;padding:12px">
      <svg width="16" height="16" viewBox="0 0 24 24" fill="${ink.text}"><path d="M20.7 5.6 18.4 3.3a1 1 0 0 0-1.4 0l-3.1 3.1-1.9-1.9-1.4 1.4 1.4 1.4L3 16.3V21h4.7l9-9 1.4 1.4 1.4-1.4-1.9-1.9 3.1-3.1a1 1 0 0 0 0-1.4zM6.9 19H5v-1.9l8.1-8.1 1.9 1.9z"/></svg>
      <span data-part="swatch" style="width:24px;height:24px;border-radius:50%;border:1px solid ${ink.line};flex:none"></span>
      <div data-part="hue" style="position:relative;flex:1;height:12px;border-radius:6px;cursor:pointer;background:linear-gradient(to right,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00)"><span data-part="hueDot" style="${knob};top:6px"></span></div>
    </div>
    <div style="display:flex;align-items:flex-start;gap:8px;padding:0 12px 12px">
      <div style="flex:1;text-align:center"><div data-part="hex" style="height:24px;line-height:24px;border:1px solid ${ink.line};border-radius:2px"></div><div style="margin-top:4px;opacity:.8">HEX</div></div>
      <svg width="16" height="24" viewBox="0 0 16 24" fill="none" stroke="${ink.text}" stroke-width="1.5"><path d="M4 9l4-4 4 4M4 15l4 4 4-4"/></svg>
    </div>`;
  // Inside the window it serves: a modal stands in the top layer, over anything added to <body>; a transformed host
  // moves a fixed child, so the picker is set back where the anchor wants it.
  (document.getElementById(hostId) ?? document.body).append(el);
  const off = el.getBoundingClientRect();
  el.style.left = `${2 * Math.round(anchor.x) - off.left}px`;
  el.style.top = `${2 * Math.round(anchor.y + anchor.height + 4) - off.top}px`;
  const part = (name) => el.querySelector(`[data-part="${name}"]`);
  let at = hsv(/^#[0-9a-f]{6}$/i.test(input.value) ? input.value : '#808080');
  const paint = () => {
    const hex = hexOf(at);
    part('field').style.background = `linear-gradient(to top,#000,transparent),linear-gradient(to right,#fff,hsl(${at.h},100%,50%))`;
    Object.assign(part('dot').style, { left: `${at.s * W}px`, top: `${(1 - at.v) * H}px`, background: hex });
    Object.assign(part('hueDot').style, { left: `${(at.h / 360) * 100}%`, background: `hsl(${at.h},100%,50%)` });
    part('swatch').style.background = hex;
    part('hex').textContent = hex;
    return hex;
  };
  paint();
  let held = null;   // 'field' | 'hue' while the button is down on it
  const move = (e) => {
    const r = part(held).getBoundingClientRect();
    const fx = Math.min(1, Math.max(0, (e.clientX - r.left) / r.width)), fy = Math.min(1, Math.max(0, (e.clientY - r.top) / r.height));
    at = held === 'hue' ? { ...at, h: fx * 359.9 } : { ...at, s: fx, v: 1 - fy };
    input.value = paint();
    input.dispatchEvent(new Event('input', { bubbles: true }));
  };
  const own = (e) => e.stopPropagation();   // a press on the picker reaches nothing under it
  for (const type of ['pointerdown', 'mousedown', 'pointerup', 'mouseup', 'click', 'dblclick']) el.addEventListener(type, own);
  el.addEventListener('pointerdown', (e) => {
    held = e.target.closest('[data-part="hue"]') ? 'hue' : e.target.closest('[data-part="field"]') ? 'field' : null;
    if (held) move(e);
  });
  const onMove = (e) => { if (held) move(e); };
  const onUp = () => { held = null; };
  el.addEventListener('pointerup', onUp);   // the picker keeps its own release from the page
  addEventListener('pointermove', onMove);
  addEventListener('pointerup', onUp);
  el.close = () => { removeEventListener('pointermove', onMove); removeEventListener('pointerup', onUp); el.remove(); };
};

// Where `hex` sits on the drawn picker: its hue on the bar, its saturation and value in the field.
const spots = (page, hex) => page.evaluate((target) => {
  const [r, g, b] = [1, 3, 5].map((i) => parseInt(target.slice(i, i + 2), 16) / 255);
  const max = Math.max(r, g, b), d = max - Math.min(r, g, b);
  const h = !d ? 0 : max === r ? ((g - b) / d + 6) % 6 : max === g ? (b - r) / d + 2 : (r - g) / d + 4;
  const s = max ? d / max : 0;
  const box = (name) => document.querySelector(`#docs-color-picker [data-part="${name}"]`).getBoundingClientRect();
  const hue = box('hue'), field = box('field');
  // A knob's middle, kept 3 px inside its own control: at an edge, half of it hangs outside.
  const centre = (name, on) => {
    const q = box(name);
    const clamp = (v, lo, span) => Math.min(lo + span - 3, Math.max(lo + 3, v));
    return { x: clamp(q.x + q.width / 2, on.x, on.width), y: clamp(q.y + q.height / 2, on.y, on.height) };
  };
  return {
    hueFrom: centre('hueDot', hue), hueTo: { x: hue.x + (h * 60 / 360) * hue.width, y: hue.y + hue.height / 2 },
    fieldFrom: centre('dot', field), fieldTo: { x: field.x + s * field.width, y: field.y + (1 - max) * field.height },
  };
}, hex);

const press = async (page, from, to, look) => {
  await page.mouse.move(from.x, from.y, { steps: look.moveSteps });
  await page.mouse.down();
  await page.mouse.move(to.x, to.y, { steps: look.moveSteps });
  await page.mouse.up();
  await settle(look.stepMs);
};

// The picker opened under `anchor` (a box), each colour of `colors` dragged in (the hue bar, then the field), then closed.
export async function pickColors(page, anchor, colors, look) {
  await page.evaluate(drawPicker, ['tl-color-input', anchor, 'toolbar-look-modal-overlay']);
  await settle(look.stepMs);
  for (const hex of colors) {
    const at = await spots(page, hex);
    await press(page, at.hueFrom, at.hueTo, look);
    await press(page, (await spots(page, hex)).fieldFrom, at.fieldTo, look);
  }
  await settle(look.stepMs);
  await page.evaluate(() => document.getElementById('docs-color-picker')?.close());
}
