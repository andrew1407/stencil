// The shared chat's suites (tests/llm/chat/pairChat*.test.js): a PairController stand-in recording what the
// chat sends it, and an app whose one chat controller records what it is asked.
import { forgetChatController, resetChatLog, sharedChatController } from '../../js/llm/chat/session.js';

// `state` patches the pairing's; `set(patch)` changes it and tells every listener, `emit(kind, value)` sends one event.
export const fakePairCtl = (state = {}) => {
  const subs = { change: new Set(), chat: new Set(), chatPost: new Set() };
  const on = (k) => (cb) => { subs[k].add(cb); return () => subs[k].delete(cb); };
  const ctl = {
    state: { role: '', status: 'idle', chatShare: false, peerName: 'Studio', peers: [], shared: ['p1'], ...state },
    subs, shared: [], entries: [], posted: [], statuses: [], registered: [], viewingNow: false,
    displayName: () => 'Studio',
    viewing: () => ctl.viewingNow,
    onChange: on('change'), onChat: on('chat'), onChatPost: on('chatPost'),
    chat: {
      share: (e) => ctl.shared.push(e && e.map((x) => ({ ...x }))),
      entry: (e) => ctl.entries.push({ ...e }),
      status: (ready) => ctl.statuses.push(ready),
      image: (type, bytes) => { ctl.registered.push({ type, bytes }); return `pic${String(ctl.registered.length).padStart(5, '0')}`; },
    },
    chatPicture: async () => { throw Object.assign(new Error('not found'), { status: 404 }); },
    postChat: async (text, images) => { ctl.posted.push({ text, images }); },
    emit: (k, v) => { for (const cb of [...subs[k]]) cb(v); },
    set: (patch) => { Object.assign(ctl.state, patch); ctl.emit('change', ctl.state); },
  };
  return ctl;
};

// A fresh transcript and an app whose controller answers `send(text, opts)` (default 'ok'), `asked` holding each
// call; or the controller `real()` makes, as the app's one.
export const pairChatApp = ({ send, controller = {}, app = {}, real = null } = {}) => {
  resetChatLog();
  const a = { storage: { activeId: 'p1' }, activeProjectId: 'p1', ...app };
  forgetChatController(a);
  const asked = [];
  const ctrl = real ? real() : { busy: false, attachments: [], ...controller,
    send: controller.send || (async (text, opts) => { asked.push({ text, ...opts }); return (await send?.(text, opts)) ?? { reply: 'ok', warnings: [], results: [] }; }) };
  sharedChatController(a, { create: () => ctrl });
  return { app: a, asked, ctrl };
};

// A guest's posted pictures as attachments without decoding them: the bytes as a data: URL, thumbnail and all.
export const keepPictures = async (images) => images.map(({ type, bytes }, i) => {
  const dataUrl = `data:${type};base64,${Buffer.from(bytes).toString('base64')}`;
  return { name: `picture ${i + 1}`, dataUrl, thumb: dataUrl };
});

export const tick = () => new Promise((r) => setTimeout(r, 5));
export const until = async (ok, tries = 400) => { for (let i = 0; i < tries && !ok(); i++) await tick(); return ok(); };
