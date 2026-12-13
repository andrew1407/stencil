import { StencilElement, hostTag, define, wireModalShell, attachSearchFilter, rowMatches, escapeHtml } from '../../base.js';
import { wireNameEditor, notify, isTouchLike, shortName, anchorPickerInput } from '../../../utils.js';
import { icon, setSelectAllFace } from '../../icons.js';
import { SORT_MODES, sortProjectItems } from './projectSort.js';
import { observeReveal } from '../../motion/reveal.js';
import { leaveThenRemove, wipeDurationMs, createFilterAnimator, filterDelta, ROW_ARRIVE_MS, ROW_ARRIVE_DELAY_MS } from '../../motion/enterLeave.js';
import { rowDustGrid, ITEM_DUST_MS, rowLeaveDust } from '../../motion/surface/tiles.js';
import { SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../../motion/surface/motion.js';
import { markIn, markOut } from '../../motion/surface/marks.js';
import { revealControls, revealBar } from '../../motion/control/revealControls.js';
import { materialize } from '../../motion/control/chatFx.js';
import { normalizeHex } from '../../../core/settings/accents.js';
import { subscribe, EVENTS } from '../../../eventBus/appBus.js';

import { DOUBLE_CLICK_MS, DRAG_SLOP_PX, rowOpenIntent, createOpenGesture, canRefreshList } from '../../../core/project/openGesture.js';
import { createRemoteListing, showsRemoteSkeletons } from '../../../core/remote/listing.js';
import { createProjectRowMenu } from './projectRowMenu.js';
import { createThumbZoom } from '../../popup/magnifier.js';
import { projectsModalInner } from '../markup.js';
import { createRemoteRow } from '../row/remoteRow.js';
import { attachRowActions, attachIncognitoActions } from '../row/actions.js';
import { createDragReorder } from '../list/dragReorder.js';
import { wireBatchActions } from '../list/batchActions.js';
import { createProjectSelection } from '../list/selection.js';
import { createLocalRow } from '../row/localRow.js';
import { createListPrefs } from '../list/prefs.js';
import { createRowMeta } from '../row/meta.js';
import { createColorPicker } from '../colorPicker.js';
import { createRowPlan } from '../row/plan.js';
import { createRenderList } from '../list/renderList.js';
import { wireListActions } from '../list/actions.js';
import { wireLiveRefresh } from '../list/liveRefresh.js';
import { serverUrls } from '../../pair/guest/target.js';

// The projects chooser / switcher. Rows are built at runtime (the static #projects-list
// stays comment-only) to keep the markup tests green.
// A host's own pairing lists its own projects again: they are its local rows already.
const listedRemotes = (app) => app.connections.remoteProjects().then((list) => {
  const own = app.pairing?.state.role === 'host' ? app.pairing.state.address : null;
  return (list || []).filter((m) => m.serverUrl !== own);
});

// A row by its id, matched as data and never in a selector: a server names its ids, and one with a quote would break it.
const rowIn = (list, id) => (id == null ? null : [...list.children].find((r) => r.dataset?.id === String(id)) ?? null);

export class StencilProjectsModal extends StencilElement {
  static inner() { return projectsModalInner(); }
  static template() { return hostTag('stencil-projects-modal', 'id="projects-modal-overlay" class="app-modal-overlay"', StencilProjectsModal.inner()); }

  wire(app) {
    const $ = (id) => document.getElementById(id);
    const overlay = $('projects-modal-overlay');
    const search = $('projects-search');
    const list = $('projects-list');
    const clearAllBtn = $('projects-clear-all');
    const filterEl = $('projects-filter');
    const sortEl = $('projects-sort');
    const searchModeEl = $('projects-search-mode');
    const closeBtn = $('projects-close');
    const store = app.storage.store;

    let peers = [];
    let incognitoPeers = [];
    // The worker echoes every tab's active id, ours included; shared by the row badge and the
    // "Open elsewhere" filter so the two never disagree.
    const isPeerOpen = (m) => peers.includes(m.id) && m.id !== app.storage.activeId;
    let filterMode = 'all';
    const hasServers = () => !!app.connections?.urls?.length;

    const { setSortMode, setSearchMode, syncControls, ...prefs } = createListPrefs({ sortEl, searchModeEl });
    const { fmtDate, projectTooltip, expiryLabel } = createRowMeta(store);

    // One cached server listing per render cycle, so mixed/date sorts interleave from one
    // snapshot; invalidated on connection/server-project changes and on each open.
    const remotes = createRemoteListing(() => listedRemotes(app));
    // Kept alive (not revoked on load) so the hover-magnify zoom can reuse them.
    const remoteObjectUrls = new Set();

    // Multi-select + the batch bar (ui/projects/list/selection.js).
    const {
      selected, doomed, selectables, batchBtns, sel, retireKey, localKey, remoteKey,
      isServerMeta, allSelected, updateBatchBar, clearSelection, toggleSelect,
    } = createProjectSelection({ batchBar: $('projects-batch-bar'), batchCount: $('projects-batch-count'), hasServers: () => hasServers() });

    // Pick a connected server (auto when only one); null when cancelled. `closeAnchor` is
    // where the dialog's dust pours back into (a row's "⋯", since the menu row is gone by then).
    const pickServer = async (message, closeAnchor = null) => {
      const urls = serverUrls(app);
      if (!urls.length) return null;
      if (urls.length === 1) return urls[0];
      return app.choose(message, { title: 'Choose server', confirmLabel: 'OK', confirmIcon: 'server', closeAnchor, options: urls.map(u => ({ value: u, label: u })) });
    };

    const { enableThumbZoom, hideZoom } = createThumbZoom();
    const { showMenu, closeMenu } = createProjectRowMenu();

    // A delete plays the row out before the rebuild.
    const rowById = (id) => rowIn(list, id);
    const render = () => rows.render();
    const beginRemoval = (opts) => rows.beginRemoval(opts);

    const scrollRowIntoView = (id) => {
      if (id == null) return;
      requestAnimationFrame(() => {
        const el = rowById(id);
        if (el && el.scrollIntoView) el.scrollIntoView({ block: 'nearest' });
      });
    };

    // Opening replaces this tab's unsaved session (or spawns a tab), so it confirms first.
    const confirmOpen = (name, newTab = false, closeAnchor = null) => app.confirm(
      newTab
        ? `Open "${shortName(name || 'Untitled')}" in a new tab?`
        : `Open "${shortName(name || 'Untitled')}" here? Any unsaved changes in the current tab will be replaced.`,
      { title: 'Open project', confirmLabel: 'Open', confirmIcon: 'folder', cancelLabel: 'Cancel', closeAnchor });

    const openColorPicker = createColorPicker({ app, list, render });

    // One local project row (ui/projects/row/localRow.js); `render` and `close` cross as thunks.
    const makeRow = createLocalRow({
      app, close: () => close(), render,
      localKey, selected, selectables, isServerMeta, toggleSelect,
      enableThumbZoom, projectTooltip, fmtDate, expiryLabel, isPeerOpen, hasServers,
      pickServer, confirmOpen, scrollRowIntoView, openColorPicker, beginRemoval, retireKey,
      rowById, showMenu, invalidateRemotes: () => invalidateRemotes(),
    });

    // One server-project row (ui/projects/row/remoteRow.js); `render`, `close`, `openRemote` and
    // `invalidateRemotes` are declared below, so they cross as thunks.
    const makeRemoteRow = createRemoteRow({
      app, close: () => close(), render,
      remoteKey, selected, selectables, toggleSelect,
      enableThumbZoom, showMenu, remoteObjectUrls,
      projectTooltip, fmtDate, confirmOpen, openRemote: (m) => openRemote(m),
      scrollRowIntoView, beginRemoval, retireKey, rowById,
      invalidateRemotes: () => invalidateRemotes(),
    });

    // Shared with the external-launch server hand-off (projectTransfer.openRemoteProject).
    const openRemote = (meta) => app.projectTransfer.openRemoteProject(meta);

    // A skipped render is picked up by the settle render / endDrag's render instead.
    const mayRefresh = () => canRefreshList({
      open: overlay.classList.contains('modal-open'),
      dragging: isDragging(),
      removing: rows.removing(),
    });

    // ensureRemotes() fills the cache once, then re-renders (deferred while a wipe or drag
    // holds). Stale-fetch dropping lives in the factory, where it is unit-tested.
    const ensureRemotes = () => {
      if (!showsServer() || !hasServers()) return;
      remotes.ensure(() => { if (mayRefresh()) render(); });
    };
    const invalidateRemotes = () => remotes.invalidate();

    const { buildItems, sortItems, rowPlan, showsServer } = createRowPlan({
      app, store, search, prefs, remotes, filterMode: () => filterMode,
      isPeerOpen, isServerMeta, makeRow, makeRemoteRow, incognitoPeers: () => incognitoPeers,
    });

    // Manual reorder + the drag-out zones (ui/projects/list/dragReorder.js).
    const { attachRowDrag, keyMeta, isDragging } = createDragReorder({
      list, overlay, app, close: () => close(), render,
      sortMode: () => prefs.sortMode(), setSortMode: (m) => setSortMode(m),
      sortItems, buildItems,
      loadOrder: prefs.loadOrder, saveOrder: prefs.saveOrder, confirmOpen, openRemote: (m) => openRemote(m),
      invalidateRemotes: () => invalidateRemotes(),
      beginRemoval, retireKey, localKey, remoteKey, rowById,
      header: { title: overlay.querySelector('.settings-header h2'), closeBtn, showMenu, closeMenu },
    });

    // Bound once; the observer picks up each rebuild's rows itself.
    observeReveal(list, '.project-row');

    const rows = createRenderList({
      app, list, search, clearAllBtn, remotes, remoteObjectUrls, rowPlan, showsServer,
      filterMode: () => filterMode, hasServers, ensureRemotes, keyMeta, attachRowDrag,
      hideZoom, closeMenu, selected, selectables, updateBatchBar,
    });
    const { shownKeys, rowByFilterKey } = rows;

    const { open, close } = wireModalShell(overlay, $('projects-btn'), closeBtn, {
      // Re-fetch the server listing on each open.
      onOpen: () => { search.value = ''; clearSelection(); invalidateRemotes(); syncControls(); render(); },
      focusOnOpen: search,
    });

    // Every filter control re-lists through the same transition (createFilterAnimator): the light
    // filter effect, never the delete's scatter — a dropped row dissolves, a kept one re-forms
    // (desktop ListFilterFade dustRowOut / dustRowIn). A keystroke mid-animation re-renders at once.
    const runFilter = createFilterAnimator({
      keys: () => shownKeys,
      next: () => rowPlan().map((e) => e.key),
      render,
      find: rowByFilterKey,
      leave: true,
    });
    attachSearchFilter(search, () => runFilter());
    filterEl.addEventListener('change', () => { filterMode = filterEl.value; runFilter(); });
    sortEl.addEventListener('change', () => { setSortMode(sortEl.value); runFilter(); });
    searchModeEl.addEventListener('change', () => { setSearchMode(searchModeEl.value); runFilter(); });

    // Batch actions over the checked rows (ui/projects/list/batchActions.js).
    wireBatchActions({
      app, batchBtns, sel, selected, selectables, doomed, clearSelection, allSelected,
      updateBatchBar, render, pickServer, beginRemoval, rowById,
      invalidateRemotes: () => invalidateRemotes(),
    });

    wireListActions({
      app, list, hasServers, selected, selectables, doomed, updateBatchBar, beginRemoval,
      close: () => close(), els: { newEditorBtn: $('projects-new-editor'), clearAllBtn },
    });
    wireLiveRefresh({
      app, store, mayRefresh, render, invalidateRemotes, open,
      setPeers: (ids) => { peers = ids; }, setIncognitoPeers: (l) => { incognitoPeers = l; },
    });
  }
}
define('stencil-projects-modal', StencilProjectsModal);
