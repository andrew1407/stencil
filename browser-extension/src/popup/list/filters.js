import { passesFilters } from '../../lib/highlight/filters.js';
import { sharedMatchesSearch } from '../../lib/image/model.js';
import { createFilterUi } from '../../lib/highlight/filterUi.js';
import { listEl, countEl, statusEl, clearStatus } from '../panelDom.js';
import { state, isPinned, isOpened } from './model.js';
import { showRows, clearRows, filterTransition } from './rows.js';

export const filterUi = createFilterUi({ doc: document, onChange: () => applyFilters() });

export let filters = {};
export const renderCount = () => {
  const total = state.all.length + state.shared.length;
  countEl.textContent = total ? `(${state.filtered.length}/${total})` : '';
};

export const applyFilters = () => {
  filters = filterUi.read();
  filterUi.save();
  state.filtered = state.all.filter(it => passesFilters(it, filters));
  // Pinned first, then opened; Array.sort is stable, so scan order holds within a group.
  const rank = (it) => (isPinned(it) ? 2 : 0) + (state.openedFirst && isOpened(it) ? 1 : 0);
  if (state.showPinned || state.openedFirst)
    state.filtered.sort((a, b) => rank(b) - rank(a));
  const showServerEl = document.getElementById('f-server-pins');
  const storeSel = document.getElementById('f-server-store');
  state.showServerPins = !showServerEl || showServerEl.checked;
  const store = (storeSel && !storeSel.hidden) ? storeSel.value : 'all';
  let sharedRows = state.shared.filter(s => sharedMatchesSearch(s, filters.search, filters.regex));
  if (!state.showServerPins) sharedRows = [];
  else if (store !== 'all') sharedRows = sharedRows.filter(s => s.serverUrl === store);
  state.filtered = state.filtered.concat(sharedRows);
  // The list is rebuilt in place, never emptied first, so its scroll holds; the transition diffs the
  // outgoing render against the new set.
  filterTransition.begin();
  renderCount();
  if (!state.all.length && !sharedRows.length) {
    clearRows();
    listEl.innerHTML = state.unread ? '' : '<li class="empty">No images found on this page.</li>';
  } else if (!state.filtered.length) {
    clearRows();
    listEl.innerHTML = '<li class="empty">No images match the filters.</li>';
  } else {
    // A redraw clears a passing status, never the note the scan left standing.
    if (state.scanNote) statusEl.textContent = state.scanNote;
    else clearStatus();
    showRows();
  }
  filterTransition.end();
};
