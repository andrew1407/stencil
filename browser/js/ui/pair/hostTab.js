// The Pairing window's Host tab: the projects to share, this browser's other tabs with a
// one-click invite, and the code invites' cards (ui/pair/invites.js), as many as the guest cap
// leaves room for. Desktop twin: dialogs/pair/PairDialogTabs.cpp.
import { escapeHtml } from '../base.js';
import { notify } from '../../utils.js';
import { wireInvites, FINISH_FIRST } from './invites.js';
import { busyWhile, gate } from './busy.js';
import { icon, spinIconOnce } from '../icons.js';
import { showRow, wireFold } from './motion.js';
import { tabLabel } from '../../net/pair/rtc/tabs.js';
import { HOST_TAB } from './peers.js';
import { accessSelect, enhanceAccess } from './host/access.js';
import { newGuestAccess } from '../../core/settings/pairAccess.js';

// `n` ticked of `total`, as the folded header still says what is shared.
const shareCount = (n, total) => (total ? `${n} of ${total}` : '');

// Two tabs showing the same picture (or none) are told apart by number: "Tab with no image (2)".
const numbered = (tabs) => {
  const seen = new Map();
  const total = new Map();
  for (const t of tabs) total.set(t.name, (total.get(t.name) || 0) + 1);
  return tabs.map((t) => {
    const n = (seen.get(t.name) || 0) + 1;
    seen.set(t.name, n);
    return { ...t, label: total.get(t.name) > 1 ? `${tabLabel(t.name)} (${n})` : tabLabel(t.name) };
  });
};

// The projects list folds under its header; `sync(animate)` after a render, `count()` after a tick.
const wireShareFold = (byId, tickedCount) => {
  const total = () => byId('pair-share-list').querySelectorAll('input[type=checkbox]').length;
  const count = () => { byId('pair-share-count').textContent = shareCount(tickedCount(), total()); };
  const fold = wireFold(byId('pair-share-fold'), byId('pair-share-list'), (animate) => sync(animate));
  const sync = (animate) => { count(); fold.sync(animate); };
  return Object.assign(sync, { count, collapse: fold.collapse });
};

// This browser's other tabs fold under their header too, counted; `sync(open, animate)` after each render.
const wireTabsFold = (byId) => {
  let last = 0;
  const fold = wireFold(byId('pair-tabs-fold'), byId('pair-tabs'), (animate) => sync(last, animate));
  const sync = (open, animate) => {
    last = open;
    byId('pair-tabs-count').textContent = open ? String(open) : '';
    fold.sync(animate);
  };
  return Object.assign(sync, { collapse: fold.collapse });
};

// Select all ticks every project and Clear all unticks them, each box's own change doing the sharing.
const wireShareAll = (byId) => {
  const btn = byId('pair-share-all');
  const boxes = () => [...byId('pair-share-list').querySelectorAll('input[type=checkbox]')];
  const every = () => { const b = boxes(); return b.length > 0 && b.every((c) => c.checked); };
  btn.addEventListener('click', () => {
    const on = !every();
    for (const c of boxes()) if (c.checked !== on) { c.checked = on; c.dispatchEvent(new Event('change', { bubbles: true })); }
  });
  return (guest) => {
    btn.querySelector('span').textContent = every() ? 'Clear all' : 'Select all';
    gate(btn, guest || !boxes().length, guest ? 'Only the host shares projects' : 'No saved projects to tick');
  };
};

// A tab invite waiting on its answer shows Cancel: the other tab may never answer. Each tab's Viewer / Editor
// (§6b) is the one its invite carries, kept across a refresh of the list.
const wireTabInvites = (ctl, list, choices, hostTicked) => list.addEventListener('click', (e) => {
  const stop = e.target.closest('[data-tab-cancel]');
  if (stop) { ctl.cancelTabInvite(stop.dataset.tabCancel); return; }
  const btn = e.target.closest('[data-tab-id]');
  if (!btn) return;
  const cancel = btn.parentElement.querySelector('[data-tab-cancel]');
  cancel.hidden = false;
  busyWhile(btn, async () => {
    try {
      await hostTicked();
      await ctl.inviteTab(btn.dataset.tabId, choices.get(btn.dataset.tabId) ?? newGuestAccess());
    } catch (err) {
      const withdrawn = err.code === 'cancelled';
      notify(withdrawn ? 'Invite withdrawn' : `Pairing failed — ${err.message}`, withdrawn ? 'info' : 'fail');
    } finally { cancel.hidden = true; }
  });
});

// Every tab row's Viewer / Editor the user left alone takes the default in force: on open, before the tabs
// answer, and as it changes.
const followTabs = (ctl, list, choices) => {
  for (const select of list.querySelectorAll('select[data-tab-access]')) {
    if (choices.has(select.dataset.tabAccess)) continue;
    select.value = newGuestAccess();
    ctl.setTabInviteAccess(select.dataset.tabAccess, select.value);
  }
};

// The projects ticked before hosting: kept across re-renders, forgotten with the window, and what hosting
// begun by an invite shares, as Start hosting does.
const wireTicks = (ctl, byId) => {
  let picked = null;   // null = the open project alone
  const ticked = () => [...byId('pair-share-list').querySelectorAll('input[type=checkbox]:checked')].map((c) => c.value);
  const hosts = () => ctl.state.role === 'host' && ctl.active;
  const host = async () => { if (!hosts()) await ctl.host({ ids: ticked() }); };
  return {
    ticked, host,
    has: (id, active) => (picked ? picked.has(id) : id === active),
    // True while not hosting: the change is a tick to remember, not a project to share now.
    kept: () => { if (hosts()) return false; picked = new Set(ticked()); return true; },
    forget: () => { picked = null; },
    thenInvite: async (add) => {
      try { await host(); } catch (err) { notify(`Couldn't start hosting — ${err.message}`, 'fail'); return; }
      await add();
    },
  };
};

export const wireHostTab = (app, ctl, byId, tabNames = new Map()) => {
  const ticks = wireTicks(ctl, byId);
  const syncFold = wireShareFold(byId, () => ticks.ticked().length);
  const syncAll = wireShareAll(byId);
  const tabsFold = wireTabsFold(byId);
  const renderShares = (s = ctl.state, animate = true) => {
    const rows = app.storage?.store?.list() || [];
    const hosting = s.role === 'host' && ctl.active;
    byId('pair-share-list').innerHTML = rows.length ? rows.map((m) => {
      const id = String(m.id);
      const on = hosting ? s.shared.includes(id) : ticks.has(id, String(app.activeProjectId));
      return `<label class="vs-inline-check"><input type="checkbox" value="${escapeHtml(id)}"${on ? ' checked' : ''}> ${escapeHtml(m.name || 'Untitled')}</label>`;
    }).join('') : '<div class="pair-empty">No saved projects yet — open an image first</div>';
    syncFold(animate);
    syncAll(s.role === 'guest');
    showRow(byId('pair-host-actions'), !hosting && s.role !== 'guest', animate, 'flex');
    Object.assign(byId('pair-follow'), { checked: s.follow !== false, disabled: s.role === 'guest' });
    Object.assign(byId('pair-chat-share'), { checked: !!s.chatShare, disabled: s.role === 'guest' });
    gate(byId('pair-invite-new'), s.role === 'guest' || invites.open || (hosting && !ctl.inviteRoom),
      s.role === 'guest' ? 'Only the host invites guests'
        : invites.open ? FINISH_FIRST : 'No room for another guest; cancel an invite first');
    invites.render(hosting, animate);
    syncTabs(s, animate);
  };
  const invites = wireInvites(ctl, byId('pair-invites'), () => renderShares());

  byId('pair-follow').addEventListener('change', (e) => { ctl.follow.on = e.target.checked; renderShares(); });
  byId('pair-chat-share').addEventListener('change', (e) => ctl.setChatShare(e.target.checked));
  byId('pair-share-list').addEventListener('change', (e) => {
    const box = e.target;
    syncFold.count();
    syncAll(ctl.state.role === 'guest');
    if (box.type !== 'checkbox' || ticks.kept()) return;
    if (box.checked) ctl.share(box.value).catch((err) => notify(`Couldn't share — ${err.message}`, 'fail'));
    else ctl.unshare(box.value);
  });

  byId('pair-host-start').addEventListener('click', (e) => busyWhile(e.currentTarget, async () => {
    try { await ctl.host({ ids: ticks.ticked() }); } catch (err) { notify(`Couldn't start hosting — ${err.message}`, 'fail'); }
  }));
  // Re-rendered after: the busy look puts back the old `disabled`, which the guest cap may have moved.
  byId('pair-invite-new').addEventListener('click', (e) => busyWhile(e.currentTarget, () => ticks.thenInvite(() => invites.add())).then(() => renderShares()));

  // A tab that already joined stands aside while it is a guest, and comes back when it leaves.
  const syncTabs = (s = ctl.state, animate = true) => {
    const joined = new Set((s.peers || []).map((p) => p.tabId).filter(Boolean));
    const rows = [...byId('pair-tabs').querySelectorAll('li[data-tab-row]')];
    let open = 0;
    for (const li of rows) {
      const free = !joined.has(li.dataset.tabRow);
      if (free) open += 1;
      showRow(li, free, animate, 'flex');
    }
    const empty = byId('pair-tabs').querySelector('.pair-empty');
    empty.textContent = rows.length ? 'Every other tab has joined' : 'No other tabs found';
    showRow(empty, !open, animate, 'flex');
    tabsFold(open, animate);
  };
  const choices = new Map();   // tab id → its Viewer / Editor, forgotten with the tab
  const renderTabs = (tabs) => {
    for (const id of [...tabNames.keys()]) if (id !== HOST_TAB) tabNames.delete(id);
    for (const id of [...choices.keys()]) if (!tabs.some((t) => t.id === id)) choices.delete(id);
    for (const t of tabs) tabNames.set(t.id, t.name);
    byId('pair-tabs').innerHTML = numbered(tabs).map((t) => `<li data-tab-row="${escapeHtml(t.id)}"><span>${escapeHtml(t.label)}</span><span class="pair-tab-acts">${accessSelect(choices.get(t.id) ?? newGuestAccess(), `data-tab-access="${escapeHtml(t.id)}"`, t.label)}<button class="btn-icon-text danger" data-tab-cancel="${escapeHtml(t.id)}" hidden data-title="Withdraw this invite">${icon('x', { size: 14 })}<span>Cancel</span></button><button class="btn-icon-text" data-tab-id="${escapeHtml(t.id)}" data-title="Invite this tab to co-edit">${icon('peers', { size: 14 })}<span>Invite</span></button></span></li>`).join('')
      + '<li class="pair-empty">No other tabs found</li>';
    enhanceAccess(byId('pair-tabs'));
    syncTabs(ctl.state, false);
  };
  const refreshTabs = async () => renderTabs(await ctl.relay.discover());
  byId('pair-tabs-refresh').addEventListener('click', (e) => { spinIconOnce(e.currentTarget); refreshTabs(); });
  wireTabInvites(ctl, byId('pair-tabs'), choices, ticks.host);
  byId('pair-tabs').addEventListener('change', (e) => {
    const id = e.target.dataset?.tabAccess;
    if (!id) return;
    choices.set(id, e.target.value);
    ctl.setTabInviteAccess(id, e.target.value);
  });
  return { render: renderShares, refreshTabs, reset: () => { ticks.forget(); invites.reset(); syncFold.collapse(); tabsFold.collapse(); },
    followDefault: () => { followTabs(ctl, byId('pair-tabs'), choices); invites.followDefault(); } };
};
