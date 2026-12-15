// The face a selector row's ghost wears once it leaves its list (ui/drag/listItemDrag.js), read off the
// computed styles of the row and the list behind it. Desktop twin: desktop/src/support/drag/listItemDrag.cpp.

// Alpha 0..1 of a computed colour: rgb()/rgba(), a slash form (color(), oklab() …) or 'transparent'.
export const alphaOf = (css) => {
  const c = String(css ?? '').trim();
  if (!c || c === 'transparent') return 0;
  const slash = /\/\s*([\d.]+)(%?)\s*\)$/.exec(c);
  if (slash) return Number(slash[1]) / (slash[2] ? 100 : 1);
  const parts = /^rgba?\(([^)]*)\)$/.exec(c)?.[1].split(',');
  return parts?.length === 4 ? Number(parts[3]) : 1;
};
const LOOK = ['color', 'borderRadius', 'fontFamily', 'fontSize', 'fontWeight', 'lineHeight', 'letterSpacing',
  'paddingTop', 'paddingRight', 'paddingBottom', 'paddingLeft'];

const px = (v) => parseFloat(v) || 0;
// A computed comma list split at its top level: a gradient's own commas stay inside its layer.
export const layersOf = (css) => {
  const out = [];
  let depth = 0;
  let from = 0;
  const s = String(css ?? '');
  for (let i = 0; i < s.length; i++) {
    if (s[i] === '(') depth++;
    else if (s[i] === ')') depth--;
    else if (s[i] === ',' && !depth) { out.push(s.slice(from, i).trim()); from = i + 1; }
  }
  out.push(s.slice(from).trim());
  return out.filter((l) => l && l !== 'none');
};
const nth = (list, i, fallback) => { const l = layersOf(list); return l.length ? l[i % l.length] : fallback; };

// The box `n`'s layer i is laid out in (its background-origin), page px.
const areaOf = (n, st, i) => {
  const r = n.getBoundingClientRect?.() ?? { left: 0, top: 0, width: 0, height: 0 };
  const origin = nth(st.backgroundOrigin, i, 'padding-box');
  const sides = origin === 'border-box' ? [] : origin === 'content-box' ? ['border*Width', 'padding*'] : ['border*Width'];
  const inset = (side) => sides.reduce((sum, k) => sum + px(st[k.replace('*', side)]), 0);
  const left = r.left + inset('Left');
  const top = r.top + inset('Top');
  return { left, top, w: r.left + r.width - inset('Right') - left, h: r.top + r.height - inset('Bottom') - top };
};

// One of `n`'s image layers as the ghost wears it: sized and placed in px so it falls behind the row
// just where the list shows it.
const placedLayer = (n, st, i, image, row) => {
  const a = areaOf(n, st, i);
  const [sw, sh = 'auto'] = nth(st.backgroundSize, i, 'auto').split(/\s+/);
  const one = (t, full) => (t.endsWith('%') ? (full * px(t)) / 100 : t.endsWith('px') ? px(t) : full);
  const w = one(sw, a.w);
  const h = one(sh === 'auto' && /cover|contain/.test(sw) ? sw : sh, a.h);
  const [px0 = '0%', py0 = '0%'] = nth(st.backgroundPosition, i, '0% 0%').split(/\s+/);
  const at = (t, room) => (t.endsWith('%') ? (room * px(t)) / 100 : px(t));
  const local = nth(st.backgroundAttachment, i, 'scroll') === 'local';
  const x = a.left - row.left + at(px0, a.w - w) - (local ? n.scrollLeft ?? 0 : 0);
  const y = a.top - row.top + at(py0, a.h - h) - (local ? n.scrollTop ?? 0 : 0);
  return { image, size: `${w}px ${h}px`, position: `${x}px ${y}px`, repeat: nth(st.backgroundRepeat, i, 'repeat') };
};

/** The row as its list shows it, for a ghost that left the list: every image layer and translucent fill
 *  from the row out, each placed as it falls behind the row, stacked over the first opaque fill ('Canvas'
 *  when none is), with the row's text, corner and padding. */
export const rowLook = (li, style = (el) => getComputedStyle(el)) => {
  const own = style(li);
  const row = li.getBoundingClientRect?.() ?? { left: 0, top: 0 };
  const layers = [];
  let base = 'Canvas';
  for (let n = li; n?.nodeType === 1; n = n.parentElement) {
    const st = n === li ? own : style(n);
    layersOf(st.backgroundImage).forEach((image, i) => layers.push(placedLayer(n, st, i, image, row)));
    const bg = st.backgroundColor;
    const a = alphaOf(bg);
    if (a >= 1) { base = bg; break; }
    if (a > 0) layers.push({ image: `linear-gradient(${bg}, ${bg})`, size: 'auto', position: '0px 0px', repeat: 'repeat' });
  }
  const look = Object.fromEntries(LOOK.map((k) => [k, own[k]]));
  const list = (k, none) => layers.map((l) => l[k]).join(', ') || none;
  return {
    ...look, backgroundColor: base, backgroundImage: list('image', 'none'), backgroundSize: list('size', 'auto'),
    backgroundPosition: list('position', '0px 0px'), backgroundRepeat: list('repeat', 'repeat'),
    backgroundOrigin: 'border-box', backgroundClip: 'border-box', backgroundAttachment: 'scroll', opacity: '1',
  };
};
export const dressRowGhost = (ghost, li) => { Object.assign(ghost.style, rowLook(li)); };
