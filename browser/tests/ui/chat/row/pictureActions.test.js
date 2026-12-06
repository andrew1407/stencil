// What a reply picture's buttons and menu do (llm-chat.md §14, ui/chat/row/pictureActions.js): the §14.3
// source, only live destinations (§14.2), and Save a copy at the open project's home under a free name.
import { test } from 'node:test';
import assert from 'node:assert';
import { stubDom } from '../../../helpers/chatTranscriptRig.js';

const PIC = { dataUrl: 'data:image/png;base64,iVBORw0KGgo=', mediaType: 'image/png', width: 4, height: 3 };
const HOST = 'https://ab12cd34.pair.invalid';

const fakeApp = ({ name = 'Cat', remote = null, states = {}, pairing = null } = {}) => {
  const saved = [];
  return {
    saved,
    activeProjectId: 'p1', image: {}, imageBaseName: 'cat', remoteLink: remote ? { address: remote } : null,
    storage: { incognito: false, temporary: false, store: { getMeta: () => (name ? { name } : null) } },
    connections: { urls: Object.keys(states), state: (u) => states[u] },
    pairing,
    projectTransfer: {
      pictureNames: async (address) => (address ? ['Cat (generated)'] : []),
      savePicture: async (call) => { saved.push(call); return 'id'; },
    },
  };
};

test('the source: the saved project, else the image base name, else nothing', async () => {
  stubDom();
  const { pictureSource } = await import('../../../../js/ui/chat/row/pictureActions.js');
  assert.deepStrictEqual(pictureSource(fakeApp()), { project: 'Cat' });
  assert.deepStrictEqual(pictureSource(fakeApp({ name: '' })), { base: 'cat' });
  assert.deepStrictEqual(pictureSource({ ...fakeApp({ name: '' }), image: null }), {});
});

test('destinations: connected servers only, never a pair address as a server, the host while writable', async () => {
  stubDom();
  const { liveDestinations } = await import('../../../../js/ui/chat/row/pictureActions.js');
  const app = fakeApp({ states: { 'https://a.example': 'connected', 'https://b.example': 'offline', [HOST]: 'connected' } });
  assert.deepStrictEqual(liveDestinations(app).map((d) => d.kind), ['local', 'server']);
  const guest = fakeApp({ states: { [HOST]: 'connected' },
    pairing: { state: { role: 'guest', status: 'joined', address: HOST, peerName: 'Mac' }, viewing: () => false } });
  assert.deepStrictEqual(liveDestinations(guest).map((d) => [d.kind, d.label]), [['local', 'Locally'], ['host', 'Mac']]);
  const viewer = fakeApp({ states: { [HOST]: 'connected' },
    pairing: { state: { role: 'guest', status: 'joined', address: HOST, peerName: 'Mac' }, viewing: () => true } });
  assert.deepStrictEqual(liveDestinations(viewer).map((d) => d.kind), ['local'], 'a viewer may not write to the host');
});

test('Save a copy goes to the open project\'s server, named free there; Save as project where picked', async () => {
  stubDom();
  const { replyPictureActions } = await import('../../../../js/ui/chat/row/pictureActions.js');
  const app = fakeApp({ remote: 'https://a.example', states: { 'https://a.example': 'connected' } });
  const acts = replyPictureActions(app);
  await acts.saveCopy(PIC);
  assert.deepStrictEqual(app.saved[0], { dataUrl: PIC.dataUrl, name: 'Cat (generated) 2', description: 'Generated from "Cat"',
    width: 4, height: 3, address: 'https://a.example', open: false });
  await acts.saveAs(PIC, acts.destinations()[0], true);
  assert.deepStrictEqual([app.saved[1].name, app.saved[1].address, app.saved[1].open], ['Cat (generated)', null, true]);
});
