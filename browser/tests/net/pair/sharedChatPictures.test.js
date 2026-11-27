// A guest's picture end to end over a loopback pairing (contracts/pair §6c): the guest posts it, the host's
// assistant turn takes it as that message's attachment, the guest's entry comes back naming it by id, and
// the guest's GET of that id answers the very bytes it sent — until the host stops sharing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { RECORD } from '../../helpers/coEditRig.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { bytesToBase64 } from '../../../js/net/pair/chat.js';
import { Emitter } from '../../../js/core/emitter.js';
import { appendChatRow, resetChatLog, sharedChatController, forgetChatController } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';

// The posted pictures as their attachments, undecoded: node has no canvas to downscale them with.
const prepare = async (images) => images.map((p, i) => ({ name: `picture ${i + 1}`, dataUrl: `data:${p.type};base64,${bytesToBase64(p.bytes)}` }));

const SECRET = 'AAECAwQFBgcICQoLDA0ODw';
const PNG = Uint8Array.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0]);
const until = async (ok, ms = 4000) => {
  const end = Date.now() + ms;
  while (!ok()) { if (Date.now() > end) throw new Error('timed out'); await new Promise((r) => setTimeout(r, 10)); }
};

// The app's pair controller over a real hosting session, as llm/chat/pairChat.js reads it.
const hostCtl = (session) => {
  const bus = new Emitter();
  const ctl = {
    get state() { return { role: 'host', status: session.status, chatShare: ctl.chatShare, peers: session.peers, shared: session.store?.ids || [], peerName: '' }; },
    chatShare: false, displayName: () => 'Host', viewing: () => false,
    onChange: (cb) => bus.on('change', cb), onChat: () => () => {}, onChatPost: (cb) => session.onChatPost(cb),
    shareChat: (e) => session.shareChat(e), chatEntry: (e) => session.chatEntry(e), chatStatus: (r) => session.chatStatus(r),
    chatImage: (type, bytes) => session.chatImage(type, bytes),
    share: (on) => { ctl.chatShare = on; bus.emit('change', ctl.state); },
  };
  return ctl;
};

test('a guest\'s picture reaches the host\'s assistant as an attachment, and the guest reads the same bytes back by id', async () => {
  resetChatLog();
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  const address = await host.host({ entries: [{ record: { ...RECORD, id: 'p1', name: 'Shared', createdAt: 1, updatedAt: 2, version: 0 }, layout: { lines: [] } }] });
  const app = { storage: { activeId: 'p1' }, activeProjectId: 'p1' };
  forgetChatController(app);
  const asked = [];
  sharedChatController(app, { create: () => ({ busy: false, attachments: [], send: async (text, opts) => {
    asked.push({ text, attachments: opts.attachments });
    return { reply: 'A tiny picture.', warnings: [], results: [] };
  } }) });
  const ctl = hostCtl(host);
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), prepare });

  const conns = new ConnectionManager({});
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: SECRET, access: 'view' });
  const guest = new PairSession({ connections: conns, name: 'Ann' });
  const heard = [];
  guest.onChat((c) => heard.push(c));
  await guest.join(b, { secret: SECRET });
  ctl.share(true);
  await until(() => heard.some((c) => c.on === true));

  await guest.postChat('', [{ type: 'image/png', data: bytesToBase64(PNG) }]);
  await until(() => asked.length === 1);
  assert.deepEqual(asked[0].attachments.map((x) => x.dataUrl), [`data:image/png;base64,${bytesToBase64(PNG)}`]);
  await until(() => heard.some((c) => c.entry?.role === 'user' && c.entry.images.length));
  const entry = heard.find((c) => c.entry?.role === 'user').entry;
  assert.equal(entry.by, 'Ann');
  assert.equal(entry.images[0].type, 'image/png');
  const blob = await guest.chatPicture(entry.images[0].id);
  assert.deepEqual(new Uint8Array(await blob.arrayBuffer()), PNG, 'the same bytes the guest sent');
  await assert.rejects(guest.chatPicture('abcd1234'), (e) => e.status === 404);

  ctl.share(false);
  await until(() => heard.some((c) => c.on === false));
  await assert.rejects(guest.chatPicture(entry.images[0].id), (e) => e.status === 404, 'gone once the host stops sharing');
  off();
  guest.leave(); host.leave();
});

test('a picture already in the transcript goes out as sharing starts, and the guest reads it', async () => {
  resetChatLog();
  appendChatRow({ role: 'user', text: 'look', attachments: [{ name: 'p', kind: 'image', dataUrl: `data:image/png;base64,${bytesToBase64(PNG)}` }] });
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  await host.host({ entries: [] });
  const app = { storage: { activeId: null }, activeProjectId: null };
  forgetChatController(app);
  sharedChatController(app, { create: () => ({ busy: false, attachments: [], send: async () => ({ reply: '', warnings: [], results: [] }) }) });
  const ctl = hostCtl(host);
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), prepare });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: SECRET, access: 'view' });
  const guest = new PairSession({ connections: new ConnectionManager({}), name: 'Ann' });
  const heard = [];
  guest.onChat((c) => heard.push(c));
  await guest.join(b, { secret: SECRET });
  ctl.share(true);
  await until(() => heard.some((c) => c.entry?.text === 'look'));
  const entry = heard.find((c) => c.entry?.text === 'look').entry;
  assert.equal(entry.images.length, 1, 'its picture is named');
  const blob = await guest.chatPicture(entry.images[0].id);
  assert.deepEqual(new Uint8Array(await blob.arrayBuffer()), PNG);
  off();
  guest.leave(); host.leave();
});
