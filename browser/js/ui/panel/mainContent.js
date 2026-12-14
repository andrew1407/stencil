import { StencilElement, hostTag, define } from '../base.js';
import { StencilTooltip } from '../tip/tooltip.js';
import { hotkeys } from '../../core/settings/hotkeys.js';
import { icon } from '../icons.js';
import { keysHtml } from '../tip/content.js';
import { formatCombo, isMacPlatform } from '../../utils/keys.js';
import { wirePanelResizer } from '../bindings/panelResizer.js';
import { createCoordFold } from './coordFold.js';
import { fitDropHint } from '../canvas/dropHintFit.js';
import { renderLinesList } from './lines/list.js';
import { isHosted } from '../fullscreen/hosted.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';

// The paste combo as KEYCAPS in this platform's glyphs (⌘V on a Mac, Ctrl+V elsewhere);
// `data-hk` lets hotkeys.updateCtxHints redraw them after a rebind.
const pasteKeys = () => keysHtml(formatCombo(hotkeys.get('paste') || 'Ctrl+V', isMacPlatform()), isMacPlatform());
// Canvas section + coordinates panel, and the panel's collapse.
export class StencilMainContent extends StencilElement {
  static inner() {
    return `
            <div class="canvas-section">
                <div class="canvas-viewport" id="canvas-viewport">
                    <!-- Incognito frame. Four separate edges rather than one CSS outline,
                         because the dashes have to DRAW ON clockwise from the top-left and
                         retract the same way out — an outline can only appear all at once.
                         Always in the DOM at zero length; body.incognito-mode gives the
                         edges their length. It traces the VIEWPORT — the whole visible
                         canvas region, picture and the empty ground beside it alike — so it
                         reads as "this editor is incognito", not as a box around the image.
                         Sticky, so it holds that edge at any zoom AND scroll offset, and
                         its height is cancelled again by the negative margin: the frame
                         must not push the canvas down by a viewport's worth of space. -->
                    <div class="incognito-frame" aria-hidden="true">
                        <i class="ig-edge ig-t"></i><i class="ig-edge ig-r"></i>
                        <i class="ig-edge ig-b"></i><i class="ig-edge ig-l"></i>
                    </div>
                    <div class="canvas-container" id="canvas-container">
                        <!-- tabindex makes the canvas focusable so a click can pull focus off the
                             chat textarea (controlsBinder pointerdown); -1 keeps it off Tab. -->
                        <canvas id="canvas" tabindex="-1"></canvas>
                        <!-- The lines layer, stacked over the picture; the pointer passes through to #canvas. -->
                        <canvas id="canvas-overlay" aria-hidden="true"></canvas>
                        <div id="zoom-rect-overlay" style="display:none;position:absolute;pointer-events:none;box-sizing:border-box;"></div>
                        ${StencilTooltip.template()}
                    </div>
                    <div class="idle-create" id="idle-create-wrap">
                        <button id="create-blank-btn" class="idle-create-btn">
                            <span class="idle-create-icon">${icon('image', { size: 32 })}</span>
                            <span>＋ Blank image</span>
                        </button>
                    </div>
                </div>
                <div class="canvas-foot">
                    <div class="coord-status" id="coord-status"></div>
                    <div class="drop-hint">${icon('lightbulb', { size: 14 })} Drag &amp; drop an <strong>image</strong> or <strong>.json</strong> anywhere on the page — or paste an image with <span class="drop-hint-keys" data-hk="paste">${pasteKeys()}</span></div>
                </div>
            </div>

            <div class="panel-resizer" id="panel-resizer"></div>

            <div class="coordinates-panel" id="coord-panel" data-dust-scope=":not(.coord-collapsed)">
                <div class="coord-panel-header" id="coord-panel-header">
                    <div class="coord-tabs" role="tablist">
                        <button id="coord-tab-points" class="coord-tab coord-tab-active" role="tab" aria-selected="true" data-tab="points" data-title="Points of the selected line">Points</button>
                        <button id="coord-tab-lines" class="coord-tab" role="tab" aria-selected="false" data-tab="lines" data-title="All lines — select, inspect or remove">Lines</button>
                    </div>
                    <button id="toggle-coord-panel" class="btn-icon" data-hk-title="togglePointsList" data-title="Hide panel">${icon('chevron-right')}</button>
                </div>
                <div id="coord-body">
                <table class="coordinates-table" id="coordinates-table">
                    <thead>
                        <tr>
                            <th>#</th>
                            <th>X px</th>
                            <th>Y px</th>
                            <th>X cm</th>
                            <th>Y cm</th>
                            <th style="width:28px;padding:4px;"></th>
                        </tr>
                    </thead>
                    <tbody id="coordinates-body">
                        <tr>
                            <td colspan="6" class="empty-message">No points yet.</td>
                        </tr>
                    </tbody>
                </table>
                <table class="coordinates-table lines-table" id="lines-list" role="tabpanel" style="display:none;">
                    <colgroup>
                        <col class="lines-index-col"><col><col class="lines-swatch-col"><col class="lines-num-col">
                        <col class="lines-swatch-col"><col class="lines-num-col"><col class="lines-count-col">
                        <col class="lines-remove-col"><col class="lines-remove-col">
                    </colgroup>
                    <thead>
                        <tr>
                            <th data-title="Line number">#</th>
                            <th data-title="Line name — double-click a row's to rename it">Name</th>
                            <th colspan="2" data-col="line" data-title="Line — its own color and thickness&#10;Drop a color or a number here: every line takes it">Line</th>
                            <th colspan="2" data-col="point" data-title="Point — its points' color and size&#10;Drop a color or a number here: every line takes it">Point</th>
                            <th class="lines-count-cell" data-title="Points">Pts</th>
                            <th class="lines-remove-cell" colspan="2"></th>
                        </tr>
                    </thead>
                    <tbody id="lines-body"></tbody>
                </table>
                </div>
            </div>
    `;
  }
  static template() { return hostTag('stencil-main-content', 'class="main-content" role="main"', StencilMainContent.inner()); }

  wire(app) {
    if (app) app.renderer.useOverlay(this.$('canvas-overlay'));
    // The sticky incognito frame needs the viewport's visible size in px: a percentage
    // resolves against the scrollable content. Resize only; sticky handles scrolling.
    const vp = document.getElementById('canvas-viewport');
    if (vp) {
      const syncFrameBox = () => {
        vp.style.setProperty('--vp-w', `${vp.clientWidth}px`);
        vp.style.setProperty('--vp-h', `${vp.clientHeight}px`);
      };
      if (typeof ResizeObserver !== 'undefined') new ResizeObserver(syncFrameBox).observe(vp);
      syncFrameBox();
    }
    const btn = document.getElementById('toggle-coord-panel');
    const panel = document.getElementById('coord-panel');
    // The chevron sits in the header the fold pins along with the table.
    const fold = createCoordFold(panel, btn.parentElement, document.getElementById('coord-body'));
    let hidden = false;
    let owed = false;   // toggled while the panel stands in the fullscreen list, which shows it open: folded once home

    btn.addEventListener('click', (e) => {
      // A pointer's or a tap's click leaves no focus behind, as the desktop's chevron takes none: a later key would ring it.
      if (e.detail > 0 || e.pointerType) btn.blur();
      hidden = !hidden;
      if (isHosted(panel)) owed = !owed;
      else fold(hidden);
      // Not swapped: animations/collapse.css spins the one chevron 180° with the panel.
      btn.dataset.title = hidden ? 'Show Last Line Points' : 'Hide panel';
      btn.dataset.tip = hotkeys.hkTitle(hidden ? 'Show Last Line Points' : 'Hide panel', 'togglePointsList');
    });

    subscribe(EVENTS.fullscreenChanged, (e) => {
      if (e?.detail?.on || !owed) return;
      owed = false;
      queueMicrotask(() => fold(hidden));   // once the layer has moved it home
    });

    // Switching to Lines reveals #lines-list and asks the app to rebuild it.
    const tabPoints = document.getElementById('coord-tab-points');
    const tabLines = document.getElementById('coord-tab-lines');
    const table = document.getElementById('coordinates-table');
    const linesList = document.getElementById('lines-list');
    const selectTab = (which) => {
      const onLines = which === 'lines';
      tabLines.classList.toggle('coord-tab-active', onLines);
      tabPoints.classList.toggle('coord-tab-active', !onLines);
      tabLines.setAttribute('aria-selected', onLines ? 'true' : 'false');
      tabPoints.setAttribute('aria-selected', onLines ? 'false' : 'true');
      table.style.display = onLines ? 'none' : '';
      linesList.style.display = onLines ? '' : 'none';
      if (onLines && app) renderLinesList(app);
    };
    tabPoints.addEventListener('click', () => selectTab('points'));
    tabLines.addEventListener('click', () => selectTab('lines'));

    // Drag sets --coord-panel-width on :root for this page's life; mirrors the desktop splitter.
    const resizer = document.getElementById('panel-resizer');
    if (resizer) wirePanelResizer(resizer, panel, { maxFactor: 0.7, track: true });
    fitDropHint(document.querySelector?.('.drop-hint'));
  }
}
define('stencil-main-content', StencilMainContent);
