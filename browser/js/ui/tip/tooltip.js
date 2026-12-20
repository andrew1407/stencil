import { StencilElement, hostTag, define } from '../base.js';
import { surfaceIn, surfaceOut, settleSurface } from '../motion/surface/surfaces.js';
import { TIP_SHOW_DELAY_MS, tipFallbackIn, tipFallbackOut, tipCopyAway } from '../motion/control/tips.js';
import { unitFixed, unitLabel } from '../../utils.js';
import { decideHover, refreshHover, scheduleReveal } from './tooltipHover.js';
import { tipsHeld, onTipsHeld } from './tipHold.js';
import { createCoordLatch } from './coordLatch.js';
import { placeTip, SCREEN_EDGE_PX, TIP_POINTER } from './placement.js';
import { getPageDimensions, pixelToPageCoords } from '../../core/parse/pageMetrics.js';
const ROW_PX = 35;           // a .tooltip-table row until one is measured: 15px text, 8px padding each side, its 1px line
// The body rows a box `room` px tall holds under its header row and 2px border (desktop tipTable fitTipRows).
export const tipRowsFit = (room, rowPx = ROW_PX) => Math.max(1, Math.floor((room - rowPx - 4) / rowPx));
const NO_MODS = Object.freeze({ altKey: false, shiftKey: false, ctrlKey: false, metaKey: false });
// ── Component: hover/coordinate tooltip ─────────────────────────
// Owns its dynamically-filled DOM and the show/hide/position logic.
export class StencilTooltip extends StencilElement {
  app = null;

  // The shared tooltip wake-up delay (motion.js; controlTooltip.js rides it too).
  static SHOW_DELAY_MS = TIP_SHOW_DELAY_MS;
  showTimer = null;       // pending reveal, armed while the delay is running
  pendingKey = null;      // the target it's armed for
  pendingReveal = null;   // …and how to actually show it, once the delay elapses
  shownKey = null;        // the target CURRENTLY on screen (or about to be, mid-timer)
  lastMarkup = null;      // what innerHTML last received: a move over the same target rebuilds nothing
  coordCells = null;      // the coordinate table's value cells, while its row labels are on screen
  lastCursor = null;      // the pointer it was last placed at: where it leaves back to
  isFlying = false;       // its entrance is still in the air: it stays where that aims
  coordLatch = createCoordLatch();   // Ctrl/⌘ tapped twice: the coordinate readout as if held
  rowPx = ROW_PX;         // a line table's body row as last measured, px
  pointer = TIP_POINTER.CURSOR;   // what it was shown for: a finger (applyTouch) places it above, not beside

  static inner() { return ''; } // content is rendered on demand by show()/showLine()
  static template() { return hostTag('stencil-tooltip', 'id="tooltip" class="tooltip"', StencilTooltip.inner()); }

  // DrawingApp sets the app ref directly in its constructor; the ready event
  // is a backstop in case the element is wired before the app assigns it.
  wire(app) {
    this.app = app;
    onTipsHeld(() => this.hide({ instant: true }));
    // Re-home the position:fixed tooltip to <body> so no ancestor transform (e.g. .container's reveal-animation identity matrix) becomes its containing block and offsets it from the cursor.
    if (this.parentElement !== document.body) document.body.appendChild(this);
  }

  applyHover(clientX, clientY, x, y, mods, immediate = false, lineAt = undefined, pointAt = undefined) {
    this.pointer = TIP_POINTER.CURSOR;
    decideHover(this, clientX, clientY, x, y, mods, immediate, lineAt, pointAt);
  }

  // What hovering (x, y) would show, at once, for a finger lifted at the client point.
  applyTouch(clientX, clientY, x, y) {
    this.pointer = TIP_POINTER.FINGER;
    decideHover(this, clientX, clientY, x, y, NO_MODS, true);
  }

  refresh(mods, immediate = true) { refreshHover(this, mods, immediate); }

  scheduleShow(key, revealFn, immediate) { scheduleReveal(this, key, revealFn, immediate); }

  show(clientX, clientY, x, y) {
    if (!this.app.tooltipEnabled) {
      this.hide();
      return;
    }
    const pageCoords = pixelToPageCoords(this.app, x, y);
    const ps = getPageDimensions(this.app);
    const u = this.app.unit;
    const lbl = unitLabel(u);
    const pageX = unitFixed(pageCoords.x, u);
    const pageY = unitFixed(pageCoords.y, u);
    const tailX = unitFixed(ps.width - pageCoords.x, u);
    const tailY = unitFixed(ps.height - pageCoords.y, u);

    const rows = [];
    if (this.app.tooltipShowScreen) rows.push(['Pixel', Math.round(x), Math.round(y)]);
    if (this.app.tooltipShowPage) rows.push([`Page (${lbl})`, pageX, pageY]);
    if (this.app.tooltipShowCoords) rows.push([`To edge (${lbl})`, tailX, tailY]);

    if (rows.length === 0) {
      this.hide();
      return;
    }

    this.showCoordRows(rows);
    this.reveal(clientX, clientY);
  }

  showLine(clientX, clientY, line, showAll) {
    if (!this.app.tooltipEnabled) {
      this.hide();
      return;
    }
    if (!line || !line.points || line.points.length === 0) {
      this.hide();
      return;
    }
    const pts = line.points;
    const u = this.app.unit;
    const lbl = unitLabel(u);
    const fmtRow = (label, p) => {
      const pc = pixelToPageCoords(this.app, p.x, p.y);
      return `<tr>
        <td><strong>${label}</strong></td>
        <td>${Math.round(p.x)}, ${Math.round(p.y)} px</td>
        <td>${unitFixed(pc.x, u)}, ${unitFixed(pc.y, u)} ${lbl}</td>
      </tr>`;
    };
    let bodyRows = '';
    let header = '';
    if (showAll || pts.length <= 2) {
      header = `<tr><th>#</th><th>Pixel</th><th>Page (${lbl})</th></tr>`;
      // Every point of a long line is asked for under Shift: the box keeps to the viewport, its last row counting the rest.
      const keep = tipRowsFit((globalThis.innerHeight ?? Infinity) - 2 * SCREEN_EDGE_PX, this.rowPx);
      const shown = pts.length <= keep ? pts : pts.slice(0, keep - 1);
      bodyRows = shown.map((p, i) => fmtRow(String(i + 1), p)).join('')
        + (shown === pts ? '' : `<tr><td><strong>…</strong></td><td colspan="2">${pts.length - shown.length} more</td></tr>`);
    } else {
      header = `<tr><th>Point</th><th>Pixel</th><th>Page (${lbl})</th></tr>`;
      bodyRows = fmtRow('Start', pts[0]) + fmtRow('End', pts[pts.length - 1]);
    }
    const hint = (!showAll && pts.length > 2)
      ? `<div style="padding:4px 10px 6px;font-size:11px;color:var(--text-muted);">Hold <strong>Shift</strong> for all ${pts.length} points</div>`
      : '';
    this.setMarkup(`<table class="tooltip-table">
      <thead>${header}</thead>
      <tbody>${bodyRows}</tbody>
    </table>${hint}`);
    const rowH = this.querySelector?.('tbody tr')?.getBoundingClientRect().height;
    if (rowH > 0) this.rowPx = rowH;
    this.reveal(clientX, clientY);
  }

  // The table is built once per set of row labels; a move under the same labels rewrites only
  // the numbers in place, so the Ctrl cursor readout never re-parses markup while it tracks.
  showCoordRows(rows) {
    const shape = rows.map(([label]) => label).join('\n');
    if (this.coordCells?.shape === shape) {
      rows.forEach(([, vx, vy], i) => {
        this.coordCells.cells[2 * i].textContent = String(vx);
        this.coordCells.cells[2 * i + 1].textContent = String(vy);
      });
      this.lastMarkup = null;
      return;
    }
    this.setMarkup(`
      <table class="tooltip-table">
        <thead>
          <tr>
            <th>Coordinate</th>
            <th>X</th>
            <th>Y</th>
          </tr>
        </thead>
        <tbody>${rows.map(([label, vx, vy]) => `
      <tr>
        <td><strong>${label}</strong></td>
        <td>${vx}</td>
        <td>${vy}</td>
      </tr>`).join('')}
        </tbody>
      </table>
    `);
    this.coordCells = { shape, cells: [...this.querySelectorAll('tbody td:not(:first-child)')] };
  }

  setMarkup(html) {
    if (html === this.lastMarkup) return;
    this.lastMarkup = html;
    this.coordCells = null;
    this.innerHTML = html;
  }

  // Only on the none↔block edge: this tooltip is re-rendered on every mousemove while it is up,
  // and a burst per frame would be both a mess and a cost.
  static IN_MS = 240;
  static OUT_MS = 170;
  dust(clientX, clientY, enter) {
    const point = { x: clientX, y: clientY };
    if ((enter ? surfaceIn : surfaceOut)(this, point, { ms: enter ? StencilTooltip.IN_MS : StencilTooltip.OUT_MS })) return;
    // The other modes as the control tips play them: slide's genie, transition's grow (and, the box gone
    // now, a shrinking copy); held where the flight aims until it lands.
    if (enter) { this.isFlying = true; if (!tipFallbackIn(this, point, () => { this.isFlying = false; })) this.isFlying = false; }
    else if (!tipCopyAway(this)) tipFallbackOut(this, point);
  }

  // Reveal at `clientX/Y`, playing the gather only when it was not already showing.
  reveal(clientX, clientY) {
    if (tipsHeld()) { this.hide(); return; }
    const wasHidden = this.style.display !== 'block';
    this.style.display = 'block';
    this.position(clientX, clientY);
    if (wasHidden) this.dust(clientX, clientY, true);
  }

  position(clientX, clientY) {
    this.lastCursor = { x: clientX, y: clientY };
    if (this.isFlying) return;
    const view = { width: window.innerWidth, height: window.innerHeight };
    const { left, top } = placeTip(this.getBoundingClientRect(), clientX, clientY, view, this.pointer);
    this.style.left = left + 'px';
    this.style.top = top + 'px';
  }

  hide({ instant = false } = {}) {
    // Drop the reveal delay along with the box — a target abandoned mid-wait must not
    // pop in late, describing whatever the cursor has since moved on to.
    clearTimeout(this.showTimer);
    this.showTimer = null;
    this.pendingKey = null;
    this.pendingReveal = null;
    this.shownKey = null;
    this.isFlying = false;
    // The box goes NOW; the cloud it leaves behind owns its own lifetime.
    // Back into the pointer it came out of (desktop CanvasTooltip lastCursor), else its own centre.
    if (this.style.display === 'block' && !instant) {
      const r = this.getBoundingClientRect?.();
      const at = this.lastCursor || (r && { x: r.left + r.width / 2, y: r.top + r.height / 2 });
      if (at) this.dust(at.x, at.y, false);
    } else if (instant || this.style.display === 'block') settleSurface(this);
    // A hide while already hidden (each move over empty canvas) must not cancel the leaving cloud.
    this.style.display = 'none';
  }
}
define('stencil-tooltip', StencilTooltip);
