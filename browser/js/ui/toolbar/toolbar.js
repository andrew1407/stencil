import { StencilElement, hostTag, define } from '../base.js';
import { hotkeys } from '../../core/settings/hotkeys.js';
import { icon } from '../icons.js';
import { wireHoverDust, foldDust, CONTROLS_DUST_IN_MS, CONTROLS_DUST_OUT_MS } from '../motion/control/tips.js';
import { revealControls, REVEAL_GROUP_IN_MS, REVEAL_GROUP_OUT_MS } from '../motion/control/revealControls.js';
import { motionMs, motionReduced } from '../motion/motionPrefs.js';
import { onWindowResize } from '../../utils.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { syncWrappedSeparators } from './separators.js';
import { wireVoiceChatToggle } from '../visuals/voiceToggle.js';
import { wireLogoColorPicker } from '../logo/accent.js';
import { wireLogoHold } from '../logo/stageTrigger.js';
import { wireLogoDrag } from '../drag/logoDrag.js';
import { toolbarTopbarHtml } from './topbar.js';
import { toolbarImageSectionsHtml, toolbarStyleSectionsHtml } from './sections.js';
import { toolbarPageSectionsHtml } from './pageSections.js';
import { wireCopyProjectMenu } from './copyMenu.js';
import { wirePairButtons } from '../pair/buttons.js';
import { offerOpener } from '../modal/registry.js';
import { followToolbarLayout } from './arrange.js';

// The rows' CSS fold (animations/collapse.css --fold-ms / --fold-out-ms), which Sliding's picture flies on.
const foldMs = (hidden) => parseFloat(getComputedStyle(document.documentElement).getPropertyValue(hidden ? '--fold-out-ms' : '--fold-ms'));

// The slot clips its badge only mid-glide (layout/topbar.css): at rest the badge's popup hangs below it.
const GLIDING = 'is-gliding';
// The badge comes and goes in the shared reveal (dust, Neon's rim round the badge itself); its bare slot
// (topbar.js) opens and closes the room by an animation of its own, so the name glides (user report).
const revealHint = (hintsBtn, live) => {
  const slot = hintsBtn.parentElement;
  if (!slot) { revealControls(hintsBtn, live, 'inline-flex'); return; }
  // The slot's own last word, not the badge's display: a leaving badge stays displayed until its reveal lands,
  // and a refresh meanwhile restarted the glide (user report).
  const was = slot.dataset.live === 'on';
  const before = !live && was ? slot.getBoundingClientRect?.().width ?? 0 : 0;   // measured only for a real close
  if (live) slot.style.display = 'inline-flex';
  revealControls(hintsBtn, live, 'inline-flex');
  slot.dataset.live = live ? 'on' : '';
  if (live === was) return;
  const close = () => { if (!slot.dataset.live) slot.style.display = 'none'; };   // unless asked back meanwhile
  if (typeof slot.animate !== 'function' || motionReduced()) { if (!live) close(); return; }
  // The badge's natural width and its gap: the reveal has already begun to narrow the badge itself.
  const natural = hintsBtn.scrollWidth + (parseFloat(getComputedStyle(hintsBtn).marginRight) || 0);
  const w = live ? natural : before, frames = [{ maxWidth: '0px' }, { maxWidth: `${w}px` }];
  const ms = motionMs(live ? REVEAL_GROUP_IN_MS : REVEAL_GROUP_OUT_MS);
  slot.classList.add(GLIDING);
  const run = slot.animate(live ? frames : frames.reverse(),
    { duration: ms, easing: live ? 'cubic-bezier(0.22, 0.61, 0.36, 1)' : 'cubic-bezier(0.45, 0, 0.55, 1)' });
  const landed = () => {
    if (!slot.getAnimations?.().some((a) => a !== run && a.playState === 'running')) slot.classList.remove(GLIDING);
    if (!live) close();
  };
  run.onfinish = landed;
  run.oncancel = landed;
};

// Owns the controls markup and the collapse/hints behaviour; the individual inputs and buttons
// are wired by DrawingApp via global ids.
export class StencilToolbar extends StencilElement {
  static inner() {
    return `
${toolbarTopbarHtml()}
            <div id="controls-body">
        <div class="controls">

${toolbarImageSectionsHtml()}

${toolbarStyleSectionsHtml()}

${toolbarPageSectionsHtml()}

            <!-- ── Section: Data ── -->
            <div class="ctrl-section">
                <div class="ctrl-section-label">Data</div>
                <div class="ctrl-section-row">
                    <button id="console-btn" class="btn-icon" data-hk-title="openConsole" data-title="Console — type commands to edit, connect and switch projects">${icon('terminal')}</button>
                    <button id="script-btn" class="btn-icon" data-hk-title="openScript" data-title="Stencil script (.stc) — write and run a script over this project">${icon('script')}</button>
                    <button id="copy-json-btn" class="btn-icon" data-hk-title="copyLayout" data-title="Copy full Layout JSON (lines + all applied edits)" data-disabled-reason="Draw at least one line to copy">${icon('clipboard')}</button>
                    <button id="download-json" class="btn-icon" data-hk-title="downloadJson" data-title="Download Layout JSON" data-disabled-reason="Draw at least one line to export">${icon('file-down')}</button>
                    <input type="file" id="upload-json" accept=".json" style="display:none;">
                    <button id="upload-json-btn" class="btn-icon" data-hk-title="uploadJson" data-title="Upload Layout JSON" data-disabled-reason="Load an image first">${icon('file-up')}</button>
                    <button id="clear-storage" class="danger btn-icon" data-hk-title="clearProject" data-title="Remove current project" data-disabled-reason="Open an image first — nothing to remove">${icon('trash')}</button>
                </div>
            </div>

            <!-- ── Section: Settings ── -->
            <div class="ctrl-section">
                <div class="ctrl-section-label">Settings</div>
                <div class="ctrl-section-row">
                    <button id="incognito-toggle" class="btn-icon" data-hk-title="toggleIncognito" data-title="Incognito — edit without saving" data-disabled-reason="Choose incognito before adding an image">${icon('incognito')}</button>
                    <button id="fullscreen-toggle" class="btn-icon" data-hk-title="fullscreen" data-title="Fullscreen">${icon('maximize')}</button>
                    <button id="theme-toggle" class="btn-icon" data-hk-title="toggleTheme" data-title="Toggle dark / light theme">${icon('moon')}</button>
                    <button id="settings-btn" class="btn-icon" data-hk-title="openHotkeys" data-title="Keyboard shortcuts">${icon('gear')}</button>
                    <button id="visuals-btn" class="btn-icon" data-hk-title="openVisuals" data-title="Default visuals &amp; highlight styles">${icon('palette')}</button>
                    <button id="info-btn" class="btn-icon" data-hk-title="openHelp" data-title="Controls &amp; shortcuts help">${icon('help')}</button>
                </div>
            </div>

        </div>
            </div><!-- /controlsBody -->
    `;
  }
  static template() { return hostTag('stencil-toolbar', 'class="controls-wrapper"', StencilToolbar.inner()); }

  wire(_app) {
    const btn = document.getElementById('toggle-controls');
    const body = document.getElementById('controls-body');
    const hintsBtn = document.getElementById('hints-btn');
    const popup = document.getElementById('hints-popup');
    // Shown by a :hover rule alone, so its sand is wired here (js/ui/motion.js).
    wireHoverDust(hintsBtn, popup);
    let hidden = false;
    // A STANDING element, hidden rather than rebuilt: a flight photographs a box already there.
    const incognitoLine = document.createElement('span');
    incognitoLine.className = 'hints-incognito';
    incognitoLine.style.display = 'none';
    // Same glyph as the info line and the toolbar toggle — one incognito mark.
    incognitoLine.innerHTML = `${icon('incognito', { size: 13 })}<span>Incognito — not saved</span>`;
    // The size sits in a text node of its own, so rewriting it never disturbs the badge.
    const sizeText = document.createTextNode('');
    popup.append(sizeText, incognitoLine);

    const refresh = () => {
      const el = document.getElementById('image-info');
      // data-size is the info line's OWN text — its incognito tag is a child element,
      // and this bubble states that fact on its own line below.
      const size = el ? (el.dataset.size ?? el.textContent) : '';
      const incognito = document.body.classList.contains('incognito-mode');
      const hasImage = /^Image Size:/.test(size);
      // Only while the toolbar is COLLAPSED: with the tool rows up the info line already says this,
      // and folded away it is hidden too (layout/infoLine.css).
      const collapsed = document.body.classList.contains('controls-collapsed');
      const live = (hasImage || incognito) && collapsed;
      // Comes and goes in the motion as any control does (the name slides aside, never jumps).
      revealHint(hintsBtn, live);
      sizeText.nodeValue = live ? (hasImage ? size : 'No image loaded') : '';
      popup.classList.toggle('has-incognito', live && incognito);
      // Comes and goes in the selected motion: dust, the slot alone in `slide`, nothing under `none`.
      revealControls(incognitoLine, live && incognito, 'flex');
    };

    btn.addEventListener('click', () => {
      hidden = !hidden;
      // The shared fold-with-dust ritual (motion.js foldDust): the tool rows come apart
      // into motes streaming up past the top edge and gather back out of it.
      foldDust(body, body, 'hidden', hidden, 'top', {
        inMs: CONTROLS_DUST_IN_MS, outMs: CONTROLS_DUST_OUT_MS,
        // A body-level state too: the info line hides with the rows (CSS), the "?" badge in its place.
        toggle: () => { body.classList.toggle('hidden', hidden); document.body.classList.toggle('controls-collapsed', hidden); },
        home: btn, pourMs: foldMs(hidden),
      });
      // The glyph is NOT swapped — animations/collapse.css spins the one chevron 180° (up ⇄ down)
      // off `#controls-body.hidden`, so the arrow turns with the fold instead of blinking.
      btn.dataset.title = hidden ? 'Show controls' : 'Hide controls';
      btn.dataset.tip = hotkeys.hkTitle(hidden ? 'Show controls' : 'Hide controls', 'toggleControls');
    });

    // The size line drives the bubble; the incognito class rides on <body>, which the
    // toggle, the chat `incognito` op and an incognito launch/adoption all set.
    new MutationObserver(refresh).observe(document.getElementById('image-info'),
      { childList: true, characterData: true, subtree: true });
    new MutationObserver(refresh).observe(document.body, { attributes: true, attributeFilter: ['class'] });
    refresh();

    offerOpener('console-overlay', this.querySelector('#console-btn'));
    wirePairButtons(this);
    const logo = this.querySelector('.app-logo');
    wireLogoColorPicker(logo, _app);
    wireLogoDrag(logo, _app, { hold: wireLogoHold(logo, _app) });
    wireVoiceChatToggle(this.querySelector('#voice-chat-btn'), _app);
    wireCopyProjectMenu(this.querySelector('#copy-project-btn'), _app);
    // The section separators follow the wrap (below): measured again whenever this
    // toolbar, or the window around the fullscreen strip the rows stand in, changes size.
    const syncSeps = () => {
      syncWrappedSeparators(this);
      const fs = document.getElementById('fs-controls-panel');
      if (fs) syncWrappedSeparators(fs);
    };
    // Every SECTION is watched too, not just the toolbar: the f(x,y) fields and the custom page's
    // W/H boxes re-wrap their row while the toolbar's own box never moves.
    const ro = typeof ResizeObserver === 'function' ? new ResizeObserver(syncSeps) : null;
    for (const el of ro ? [this, ...this.querySelectorAll('.ctrl-section')] : []) ro.observe(el);
    this.unwatchLayout?.();
    this.unwatchLayout = followToolbarLayout(this, (shown) => { for (const sec of shown) ro?.observe(sec); syncSeps(); });
    onWindowResize(syncSeps);
    subscribe(EVENTS.fullscreenChanged, () => setTimeout(syncSeps, 0));
    syncSeps();
  }
}

// The pieces the toolbar wires but does not own — re-exported, since the suites and
// appContainer.js always found them here.
export { syncWrappedSeparators, WRAPPED_SEP_CLASS } from './separators.js';
export { wireLogoColorPicker } from '../logo/accent.js';

define('stencil-toolbar', StencilToolbar);
