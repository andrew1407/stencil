// ── window.stencil: the Line and Point wrappers ─────────────────
// Extracted from stencilApi.js. Mutually recursive (a Line lists Points, a removed Point
// hands back its Line), so they share one factory. `setFacade` supplies the frozen facade
// the wrappers fall back to for chaining — it exists only after createStencil finishes.
import { pointColorOf } from '../core/draw/renderer.js';
import { toHexColor } from '../core/settings/accents.js';
import { str } from './coerce.js';
import { setPointCoord, removePoint, removeLine } from '../core/line/editOps.js';
import { lineNameOf, renameLine, setLineHidden } from '../core/line/selection.js';
import { CHANGE, changed } from '../core/app/changes.js';
import { storedSize } from '../core/settings/limits.js';
import { assertEditable } from '../core/app/viewerLock.js';
import { gateWrites } from './shell/gate.js';

// The members that write: a viewer guest's script changes nothing on its host's project (§6b).
const POINT_WRITES = ['x', 'y', 'move', 'remove'];
const LINE_WRITES = ['color', 'pointColor', 'thickness', 'pointSize', 'style', 'fillColor', 'name', 'hidden', 'hide', 'show',
  'apply', 'move', 'rotate', 'add', 'remove', 'join'];

export const createLineWrappers = ({ app, guard }) => {
  let stencil;   // the facade, handed over once it is built

  // ── Point: wraps one {x,y} in a line's points (crop-local px). lineIdx === -1 is
  // the in-progress currentLine (matches the coord table's target resolution). ──
  const makePoint = (lineIdx, ptIdx) => {
    const raw = () => {
      const line = lineIdx === -1 ? app.currentLine : app.lines[lineIdx];
      return line ? line.points[ptIdx] : null;
    };
    let point = {
      get lineIdx() { return lineIdx; },
      get ptIdx() { return ptIdx; },
      get x() { const p = raw(); return p ? p.x : undefined; },
      get y() { const p = raw(); return p ? p.y : undefined; },
      set x(v) { setPointCoord(app, lineIdx, ptIdx, 'x', v); },
      set y(v) { setPointCoord(app, lineIdx, ptIdx, 'y', v); },
      // Absolute set of x/y (and optionally the parent line's point size).
      apply({ x, y, size } = {}) {
        if (x != null) point.x = x;
        if (y != null) point.y = y;
        if (size != null) {
          assertEditable(app); const line = lineIdx === -1 ? app.currentLine : app.lines[lineIdx];
          if (line) { line.pointSize = storedSize(Number(size)); app.saveHistory(); app.renderer.redraw(); changed(app, CHANGE.lines); }
        }
        return point;
      },
      // Relative move by pixels on either axis.
      move({ x, y } = {}) {
        const p = raw();
        if (!p) return point;
        if (x != null) setPointCoord(app, lineIdx, ptIdx, 'x', p.x + Number(x));
        if (y != null) setPointCoord(app, lineIdx, ptIdx, 'y', p.y + Number(y));
        return point;
      },
      // Remove this point; empties the line → the line is dropped too. Returns the
      // owning line (or the facade if the line is gone) so chaining stays useful.
      remove() {
        if (raw()) removePoint(app, lineIdx, ptIdx);
        return (lineIdx === -1 || !app.lines[lineIdx]) ? stencil : makeLine(lineIdx);
      },
    };
    point = guard(gateWrites(point, POINT_WRITES, () => assertEditable(app)));   // reassign so chained returns hand back the guarded proxy
    return point;
  };

  // ── Line ──
  const makeLine = (startIdx) => {
    let idx = startIdx;                       // may shift when an earlier line is removed
    const obj = () => app.lines[idx];
    // One undo step; the Lines tab follows, and the bar when this line is the one it shows.
    const commit = () => {
      app.saveHistory();
      app.renderer.redraw();
      changed(app, CHANGE.lines);
      if (idx === app.selectedLineIdx && obj()) app.showSelectionPanel(obj());
    };
    const setProp = (prop, value) => { const l = obj(); if (l) { l[prop] = value; commit(); } };
    let line = {
      get idx() { return idx; },
      get points() { const l = obj(); return l ? l.points.map((_, i) => makePoint(idx, i)) : []; },
      // Recolouring the stroke pins an inherit-fallback point colour first, so already-drawn
      // points keep their rendered colour (same rule as applySelectionChange).
      get color() { return obj()?.color; },
      set color(v) {
        const l = obj();
        if (!l) return;
        if (!l.pointColor) l.pointColor = l.color;
        l.color = toHexColor(str(v));
        commit();
      },
      // Point colour for THIS line. Reading reports the colour it actually draws in
      // (falling back to the stroke); assigning null/'' clears it back to that fallback.
      get pointColor() { const l = obj(); return l ? pointColorOf(l) : undefined; },
      set pointColor(v) { setProp('pointColor', v == null || v === '' ? '' : toHexColor(str(v))); },
      get thickness() { return obj()?.thickness; }, set thickness(v) { setProp('thickness', storedSize(Number(v))); },
      get pointSize() { return obj()?.pointSize; }, set pointSize(v) { setProp('pointSize', storedSize(Number(v))); },
      get style() { return obj()?.style; }, set style(v) { setProp('style', str(v)); },
      get fillColor() { return obj()?.fillColor; }, set fillColor(v) { setProp('fillColor', v == null ? 'transparent' : toHexColor(str(v))); },
      // The Lines tab's label ('' = unnamed) and its eye: a hidden line is neither drawn nor hit.
      get name() { return obj()?.name ?? ''; }, set name(v) { renameLine(app, idx, v); },
      get hidden() { return !!obj()?.hidden; }, set hidden(v) { setLineHidden(app, idx, !!v); },
      hide() { setLineHidden(app, idx, true); return line; },
      show() { setLineHidden(app, idx, false); return line; },
      // Batch style update. Accepts color/pointColor/thickness/pointSize/style/fillColor/name/hidden.
      apply(opts = {}) {
        const l = obj();
        if (!l) return line;
        if (opts.color != null) {
          if (!l.pointColor) l.pointColor = l.color;   // see the color setter
          l.color = toHexColor(str(opts.color));
        }
        if (opts.pointColor != null) l.pointColor = opts.pointColor === '' ? '' : toHexColor(str(opts.pointColor));
        if (opts.thickness != null) l.thickness = storedSize(Number(opts.thickness));
        const ms = opts.pointSize;
        if (ms != null) l.pointSize = storedSize(Number(ms));
        if (opts.style != null) l.style = str(opts.style);
        if (opts.fillColor != null) l.fillColor = opts.fillColor === 'transparent' ? 'transparent' : toHexColor(str(opts.fillColor));
        if (opts.name != null) l.name = lineNameOf(opts.name);
        if (opts.hidden != null) l.hidden = !!opts.hidden;
        commit();
        return line;
      },
      // Translate every point by pixel deltas.
      move({ x = 0, y = 0 } = {}) {
        const l = obj();
        if (!l) return line;
        const dx = Number(x) || 0, dy = Number(y) || 0;
        for (const p of l.points) { p.x += dx; p.y += dy; }
        commit(); app.coordTable.update(l.points, idx);
        return line;
      },
      // Rotate the points by `deg` clockwise around `pivot` ({x,y}) or the bbox centre.
      rotate(deg, pivot) {
        const l = obj();
        if (!l || !l.points.length) return line;
        const cx = pivot?.x ?? (Math.min(...l.points.map(p => p.x)) + Math.max(...l.points.map(p => p.x))) / 2;
        const cy = pivot?.y ?? (Math.min(...l.points.map(p => p.y)) + Math.max(...l.points.map(p => p.y))) / 2;
        const rad = (Number(deg) || 0) * Math.PI / 180, cos = Math.cos(rad), sin = Math.sin(rad);
        for (const p of l.points) {
          const dx = p.x - cx, dy = p.y - cy;
          p.x = cx + dx * cos - dy * sin;
          p.y = cy + dx * sin + dy * cos;
        }
        commit(); app.coordTable.update(l.points, idx);
        return line;
      },
      // Insert a point. `at.neighbour` ({x,y} or index) + `at.after` choose the slot.
      add(point, at = {}) {
        const l = obj();
        if (!l || !point) return line;
        const pt = { x: Number(point.x) || 0, y: Number(point.y) || 0 };
        let i = l.points.length;
        if (at.neighbour != null) {
          const n = typeof at.neighbour === 'number'
            ? at.neighbour
            : l.points.findIndex(p => p.x === at.neighbour.x && p.y === at.neighbour.y);
          if (n >= 0) i = at.after === false ? n : n + 1;
        }
        l.points.splice(i, 0, pt);
        commit(); app.coordTable.update(l.points, idx);
        return line;
      },
      // Remove a point by index or by a point reference ({x,y} or a Point wrapper).
      remove(indexOrPoint) {
        const l = obj();
        if (!l) return line;
        let i = indexOrPoint;
        if (typeof indexOrPoint !== 'number') {
          const ref = indexOrPoint && typeof indexOrPoint === 'object' ? { x: indexOrPoint.x, y: indexOrPoint.y } : null;
          i = ref ? l.points.findIndex(p => p.x === ref.x && p.y === ref.y) : -1;
        }
        if (i >= 0) removePoint(app, idx, i);
        return line;
      },
      // Append another line's points to this one and drop the other line.
      join(other) {
        const l = obj();
        const oIdx = other && typeof other.idx === 'number' ? other.idx : -1;
        const o = oIdx >= 0 ? app.lines[oIdx] : null;
        if (!l || !o || oIdx === idx) return line;
        l.points.push(...o.points.map(p => ({ x: p.x, y: p.y })));
        removeLine(app, oIdx);                   // saves history + redraws
        if (oIdx < idx) idx -= 1;               // our index shifts if the other was before us
        return line;
      },
    };
    line = guard(gateWrites(line, LINE_WRITES, () => assertEditable(app)));   // reassign so chained returns hand back the guarded proxy
    return line;
  };

  return { makePoint, makeLine, setFacade: (f) => { stencil = f; } };
};
