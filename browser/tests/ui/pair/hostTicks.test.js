// The Host tab's ticks before hosting (js/ui/pair/hostTab.js wireTicks): they survive a re-render, are what
// Start hosting, New invite and a tab's Invite share when they begin hosting, and go with the window's reset.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installMenuDom, descendants } from '../../helpers/menuDom.js';

const toasts = [];
const doc = installDom({}, {
  window: { addEventListener() {}, removeEventListener() {} },
  getComputedStyle: () => ({ display: 'block', paddingTop: '0', paddingBottom: '0', marginBottom: '0', flexDirection: 'row' }),
});
doc.register('notify-balloon', createStubElement('div', { notify: (msg) => toasts.push(msg) }));

const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { wireHostTab } = await import('../../../js/ui/pair/hostTab.js');

// The share list as the tab writes it: its innerHTML's checkboxes, each answering to a change.
const shareList = () => {
  const list = createStubElement('div');
  let boxes = [];
  Object.defineProperty(list, 'innerHTML', {
    get: () => '',
    set: (html) => {
      list.html = String(html);
      boxes = [...String(html).matchAll(/<input type="checkbox" value="([^"]*)"( checked)?>/g)]
        .map(([, value, on]) => ({ type: 'checkbox', value, checked: !!on }));
    },
  });
  list.querySelectorAll = (sel) => (sel.endsWith(':checked') ? boxes.filter((b) => b.checked) : boxes);
  list.box = (id) => boxes.find((b) => b.value === id);
  list.tick = (id, on = true) => { const b = list.box(id); b.checked = on; list.dispatch('change', { target: b }); };
  list.ticked = () => boxes.filter((b) => b.checked).map((b) => b.value);
  return list;
};

const rig = ({ active = 'p1', count = 3, metas = null } = {}) => {
  const els = new Map([['pair-share-list', shareList()]]);
  const byId = (id) => {
    if (!els.has(id)) els.set(id, createStubElement('div', { querySelector: () => createStubElement('span'), parentElement: createStubElement('div') }));
    return els.get(id);
  };
  const calls = [];
  const ctl = {
    state: { role: '', status: 'idle', shared: [], peers: [], follow: true, chatShare: false },
    active: false, inviteRoom: 1, follow: { on: true },
    host: async ({ ids }) => { calls.push(['host', ids]); ctl.active = true; ctl.state = { ...ctl.state, role: 'host', status: 'hosting', shared: ids }; },
    share: async (id) => { calls.push(['share', id]); },
    unshare: (id) => { calls.push(['unshare', id]); },
    invite: async () => { calls.push(['invite']); throw new Error('no card in this rig'); },
    inviteTab: async (id, access) => { calls.push(['inviteTab', id, access]); },
    cancelTabInvite() {}, setTabInviteAccess() {}, setChatShare() {},
    relay: { discover: async () => [] },
  };
  const ids = Array.from({ length: count }, (_, i) => `p${i + 1}`);
  const app = { activeProjectId: active, storage: { store: { list: () => metas ?? ids.map((id) => ({ id, name: id.toUpperCase() })) } } };
  const tab = wireHostTab(app, ctl, byId);
  tab.render(ctl.state, false);
  return { tab, ctl, calls, byId, list: byId('pair-share-list') };
};
const settle = () => new Promise((r) => setTimeout(r, 0));

test('before hosting the open project alone is ticked, and a tick shares nothing yet', () => {
  const { list, calls } = rig();
  assert.deepEqual(list.ticked(), ['p1']);
  list.tick('p3');
  assert.deepEqual(calls, [], 'a tick is remembered, not shared');
});

test('ticks survive the re-render that toggling "Guests follow my editor" makes', () => {
  const { list, byId, ctl } = rig();
  list.tick('p3');
  list.tick('p1', false);
  byId('pair-follow').dispatch('change', { target: { checked: false } });
  assert.equal(ctl.follow.on, false);
  assert.deepEqual(list.ticked(), ['p3'], 'the list was rebuilt with the ticks it had');
  list.tick('p3', false);
  byId('pair-follow').dispatch('change', { target: { checked: true } });
  assert.deepEqual(list.ticked(), [], 'none ticked stays none, not the open project again');
});

test('Start hosting shares what is ticked', async () => {
  const { list, byId, calls } = rig();
  list.tick('p2');
  byId('pair-follow').dispatch('change', { target: { checked: false } });
  byId('pair-host-start').dispatch('click', { currentTarget: byId('pair-host-start') });
  await settle();
  assert.deepEqual(calls, [['host', ['p1', 'p2']]]);
});

test('New invite starts hosting with the ticks, then makes its invite; already hosting, it only invites', async () => {
  const { list, byId, calls } = rig();
  list.tick('p3');
  list.tick('p1', false);
  byId('pair-invite-new').dispatch('click', { currentTarget: byId('pair-invite-new') });
  await settle();
  assert.deepEqual(calls, [['host', ['p3']], ['invite']]);
  byId('pair-invite-new').dispatch('click', { currentTarget: byId('pair-invite-new') });
  await settle();
  assert.deepEqual(calls.map((c) => c[0]), ['host', 'invite', 'invite'], 'hosting is not started twice');
});

test('a tab\'s Invite starts hosting with the ticks first', async () => {
  const { list, byId, calls } = rig();
  list.tick('p2');
  const cancel = { hidden: true };
  const btn = createStubElement('button', { parentElement: { querySelector: () => cancel } });
  btn.dataset.tabId = 't7';
  byId('pair-tabs').dispatch('click', { target: { closest: (sel) => (sel === '[data-tab-id]' ? btn : null) } });
  await settle();
  assert.deepEqual(calls, [['host', ['p1', 'p2']], ['inviteTab', 't7', 'view']]);
  assert.equal(cancel.hidden, true, 'its Cancel is put away again');
});

test('while hosting a tick shares or unshares at once, and the list shows what is shared', async () => {
  const { tab, list, byId, calls, ctl } = rig();
  list.tick('p2');
  byId('pair-host-start').dispatch('click', { currentTarget: byId('pair-host-start') });
  await settle();
  tab.render(ctl.state, false);
  assert.deepEqual(list.ticked(), ['p1', 'p2']);
  list.tick('p3');
  list.tick('p1', false);
  assert.deepEqual(calls.slice(1), [['share', 'p3'], ['unshare', 'p1']]);
});

test('reset forgets the ticks: the next opening ticks the open project alone', () => {
  const { tab, list, ctl } = rig();
  list.tick('p2');
  list.tick('p3');
  tab.render(ctl.state, false);
  assert.deepEqual(list.ticked(), ['p1', 'p2', 'p3']);
  tab.reset();
  tab.render(ctl.state, false);
  assert.deepEqual(list.ticked(), ['p1']);
});

test('every saved project is offered to share, however many there are', () => {
  const { list, byId } = rig({ count: 75 });
  assert.equal(list.querySelectorAll('input[type=checkbox]').length, 75, 'none hidden past a cap');
  list.tick('p75');
  assert.equal(byId('pair-share-count').textContent, '2 of 75');
});

test('each fold opens and shuts on its header, says so, and shuts again at the window\'s reset', () => {
  const { tab, byId, ctl } = rig();
  const folds = ['pair-share-fold', 'pair-tabs-fold'];
  assert.deepEqual(folds.map((id) => byId(id).getAttribute('aria-expanded')), ['false', 'false'], 'every opening starts shut');
  for (const id of folds) byId(id).dispatch('click', { currentTarget: byId(id) });
  assert.deepEqual(folds.map((id) => byId(id).getAttribute('aria-expanded')), ['true', 'true']);
  byId('pair-share-fold').dispatch('click', { currentTarget: byId('pair-share-fold') });
  assert.equal(byId('pair-share-fold').getAttribute('aria-expanded'), 'false');
  tab.reset();
  tab.render(ctl.state, false);
  assert.deepEqual(folds.map((id) => byId(id).getAttribute('aria-expanded')), ['false', 'false']);
});

// A project's name is the user's or a file's, a tab's name is the picture it shows: both reach the lists as text.
test('a hostile project name, project id and tab name are escaped in the lists', async () => {
  const hostile = '"><img src=x onerror=alert(1)>';
  const escaped = '&quot;&gt;&lt;img src=x onerror=alert(1)&gt;';
  const { tab, byId, ctl } = rig({ metas: [{ id: hostile, name: hostile }] });
  ctl.relay.discover = async () => [{ id: hostile, name: hostile }];
  await tab.refreshTabs();
  const parser = installMenuDom();
  parser.restore();
  const parsed = (html) => Object.assign(parser.createElement('div'), { innerHTML: html });
  const shares = parsed(byId('pair-share-list').html);
  const tabs = parsed(byId('pair-tabs').innerHTML);
  for (const root of [shares, tabs]) {
    assert.deepEqual(descendants(root).filter((n) => n.tagName === 'IMG'), [], 'no element is made from a name');
  }
  assert.equal(shares.children.length, 1);
  assert.equal(shares.children[0].textContent.trim(), escaped);
  assert.equal(shares.querySelector('input').value, escaped);
  const [li] = tabs.children;
  assert.equal(li.dataset.tabRow, escaped);
  assert.equal(li.children[0].textContent, `Tab · ${escaped}`);
  assert.equal(li.querySelector('select').dataset.tabAccess, escaped);
  assert.equal(li.querySelector('select').getAttribute('aria-label'), `What Tab · ${escaped} may do`);
  assert.deepEqual(li.querySelectorAll('button').map((b) => b.dataset.tabCancel ?? b.dataset.tabId), [escaped, escaped]);
});
