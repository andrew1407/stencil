// The Pairing window's status band: what the pairing is doing and Disconnect, and the toasts that say
// it with the window shut. A verification code belongs to one host–guest pair: a guest's sits on the
// status line, a host's guests each show their own in the Host tab's list (ui/pair/host/guests.js, §8).
// Desktop twin: app/pair/PairController.cpp (sayStatus, sayPeer).
import { showControl, showRow } from './motion.js';
import { tabLabel } from '../../net/pair/rtc/tabs.js';
import { notify } from '../../utils.js';

// The key a guest keeps the inviting tab's name under in the window's tab names.
export const HOST_TAB = '@host';

const WORDS = {
  idle: 'Not paired', hosting: 'Hosting', joining: 'Joining…', joined: 'Joined', ended: 'Pairing ended',
};
const ENDED = {
  leaving: 'the other side left', badSecret: 'the invite did not match', refused: 'the host said no',
  idle: 'the other side went quiet', linkLost: 'the connection dropped', tooManyGuests: 'the host is full',
  removed: 'the host removed you',
};

export const statusText = (s) => {
  // The guests list under the band names and counts them (user report): the band only says it hosts.
  if (s.status === 'hosting') return s.peers.length ? 'Hosting' : 'Hosting — waiting for a guest';
  if (s.status === 'joined') return `Joined ${s.peerName || 'the host'}`;
  if (s.status === 'ended' && s.endCode) return `Pairing ended — ${ENDED[s.endCode] || s.endCode}`;
  return WORDS[s.status] || s.status;
};

// A peer that is another tab of this browser shows that tab's name; the hello only names the device.
export const wirePeers = (ctl, byId, tabNames = new Map()) => {
  const band = byId('pair-status-band');
  const named = (id, name) => (tabNames.has(id) ? tabLabel(tabNames.get(id)) : name);
  const render = (state = ctl.state, animate = false) => {
    if (state.status === 'idle' || state.status === 'ended') tabNames.delete(HOST_TAB);
    const s = state.role === 'guest' ? { ...state, peerName: named(HOST_TAB, state.peerName) } : state;
    showRow(band, s.status !== 'idle', animate);
    byId('pair-status').textContent = statusText(s);
    byId('pair-verify-wrap').hidden = !s.verification || s.role !== 'guest' || s.status !== 'joined';
    byId('pair-verify').textContent = s.verification;
    showControl(byId('pair-leave'), ctl.active, animate);
  };
  byId('pair-leave').addEventListener('click', () => ctl.leave());
  return { render };
};

const ROLE = Object.freeze({ edit: 'an editor', view: 'a viewer' });
const roleLine = (access) => `${ROLE[access] || ROLE.edit}${access === 'view' ? ' — its projects are read-only here' : ''}`;
const why = (code) => ENDED[code] || code || ENDED.linkLost;
// A file kind a guest may delete (§6): `video`, `chat` (the saved assistant chat) or `variant1`–`variant8`.
export const fileWords = (kind) => (kind === 'video' ? 'the video' : kind === 'chat' ? 'the saved chat'
  : /^variant\d$/.test(kind || '') ? `variant ${kind.slice(7)}` : String(kind || 'a file'));

// Every road in says the same (contract §6b): a guest's join with its access, the host's change to it, a
// failed join or a dropped link; a host's guests coming, changing and going. This side's own Disconnect says nothing.
export const wireNotices = (ctl, tabNames = new Map(), say = notify) => {
  let was = ctl.state;
  const names = new Map();   // a host's guest id -> the name it came in under, for its leaving
  const host = (s) => (tabNames.has(HOST_TAB) ? tabLabel(tabNames.get(HOST_TAB)) : s.peerName || 'the host');
  const offState = ctl.onChange((s) => {
    const prev = was;
    was = s;
    if (s.status === 'joined' && prev.status !== 'joined') say(`Joined ${host(s)} as ${roleLine(s.access)}`, 'ok');
    else if (s.status === 'joined' && s.access !== prev.access) say(`${host(s)} made you ${roleLine(s.access)}`, s.access === 'view' ? 'info' : 'ok');
    if (s.status !== 'ended' || prev.status === 'ended') return;
    names.clear();
    if (s.left) return;
    if (s.role === 'host') say(`Hosting ended — ${why(s.endCode)}`, 'fail');
    else if (prev.status === 'joined' && s.endCode === 'leaving') say(`${host(s)} ended the pairing session — its shared projects were closed here`, 'info');
    else if (prev.status === 'joined') say(`Disconnected from ${host(s)} — ${why(s.endCode)}`, 'fail');
    else say(`Couldn't join ${host(s)} — ${why(s.endCode)}`, 'fail');
  });
  const offPeer = ctl.onPeer(({ type, guest, code, kind, project }) => {
    const p = ctl.state.peers.find((x) => x.id === guest.id);
    const name = names.get(guest.id) || (p?.tabId && tabNames.has(p.tabId) ? tabLabel(tabNames.get(p.tabId)) : guest.name || 'A guest');
    if (type === 'joined') {
      names.set(guest.id, name);
      say(`${name} joined as ${ROLE[guest.access] || ROLE.edit}${p?.verification ? ` — code ${p.verification}` : ''}`, 'ok');
    } else if (type === 'access') say(`${name} is now ${ROLE[guest.access] || ROLE.edit}`, 'ok');
    else if (type === 'fileRemoved') say(`${name} removed ${fileWords(kind)} of “${project || 'a shared project'}”`, 'info');
    else if (type === 'left') {
      names.delete(guest.id);
      say(code === 'removed' ? `Removed ${name}` : code === 'leaving' ? `${name} left` : `${name} dropped out — ${why(code)}`, 'info');
    }
  });
  return () => { offState(); offPeer(); };
};
