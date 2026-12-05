// A chat opening shows its transcript where it will land (js/ui/chat/panel/scrollMemory.js through openState.js):
// a shut transcript is display:none and reads scrollTop 0, so its end, or the place the reader scrolled up to, is put
// back before the entrance measures and photographs the panel (user report: it flew in at its top, then jumped). A float
// dropped open by its toolbar icon forms out of the cursor; its close, and a plain open, fly from and to the icon.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { wireBothSurfaces } from '../../../helpers/chatSurfacesRig.js';
import { dropAnchor } from '../../../../js/ui/drag/iconDrag.js';

const CONTENT = 2000, VIEW = 300;

// The transcript laid out only while its panel is open; a shut one clamps its scroll to 0 as display:none does.
const rig = async () => {
  const s = await wireBothSurfaces();
  const { host, transcript } = s.panel;
  const shown = () => host.classList.contains('chat-open');
  let top = 0;
  Object.defineProperties(transcript, {
    clientHeight: { get: () => (shown() ? VIEW : 0) },
    scrollHeight: { get: () => (shown() ? CONTENT : 0) },
    scrollTop: {
      get: () => { if (!shown()) top = 0; return top; },
      set: (v) => { top = shown() ? Math.max(0, Math.min(CONTENT - VIEW, v)) : 0; },
    },
  });
  // The entrance's first read of the panel's box is the moment it starts: the scroll it would photograph.
  const atMotion = [];
  host.getBoundingClientRect = () => {
    if (shown()) atMotion.push(transcript.scrollTop);
    return { left: 80, top: 80, right: 440, bottom: 520, width: 360, height: 440 };
  };
  const scroll = (to) => { transcript.scrollTop = to; transcript.fire('scroll'); };
  return { s, transcript, atMotion, scroll };
};

test('a chat opens on its transcript\'s end before its entrance measures it', async () => {
  const { s, transcript, atMotion } = await rig();
  s.app.chat.dock('float');
  s.app.chat.open();
  assert.ok(atMotion.length > 0, 'the entrance measured the open panel');
  assert.equal(atMotion[0], CONTENT - VIEW, 'the motion starts at the end');
  assert.equal(transcript.scrollTop, CONTENT - VIEW, 'and lands there');
});

test('reopened, a chat comes back at the end, or where the reader scrolled up to', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { s, transcript, atMotion, scroll } = await rig();
  const shut = () => { s.app.chat.close(); t.mock.timers.tick(5000); };
  s.app.chat.dock('float');
  s.app.chat.open();
  shut();
  assert.equal(transcript.scrollTop, 0, 'shut, it reads its top');
  atMotion.length = 0;
  s.app.chat.open();
  assert.equal(atMotion[0], CONTENT - VIEW, 'at the end again');
  scroll(500);
  shut();
  atMotion.length = 0;
  s.app.chat.open();
  assert.equal(atMotion[0], 500, 'the place scrolled up to');
  assert.equal(transcript.scrollTop, 500);
});

const ICON = { left: 600, top: 20, right: 628, bottom: 48, width: 28, height: 28 };
const flight = (host) => [host.style['--modal-dx'], host.style['--modal-dy']];

test('a float dropped open forms out of the cursor, and its close flies home to the icon', async () => {
  const s = await wireBothSurfaces();
  s.doc.getElementById('chat-btn').rect = ICON;
  const host = s.panel.host;
  s.app.chat.openAt({ x: 300, y: 200 }, { from: dropAnchor(300, 200) });
  assert.ok(host.classList.contains('chat-dock-float') && host.classList.contains('chat-open'));
  assert.equal(host.style.left, '300px', 'its top-left corner on the release point');
  assert.equal(host.style.top, '200px');
  // The float is 360 × 440 at (300, 200), so its centre is (480, 420).
  assert.deepEqual(flight(host), [`${300 - 480}px`, `${200 - 420}px`], 'out of the cursor');
  s.app.chat.close();
  assert.deepEqual(flight(host), [`${614 - 480}px`, `${34 - 420}px`], 'home to the icon');
});

test('a plain open of the float flies out of the icon', async () => {
  const s = await wireBothSurfaces();
  s.doc.getElementById('chat-btn').rect = ICON;
  s.app.chat.dock('float');
  s.app.chat.open();
  // The default float sits at (80, 80), 360 × 440: its centre is (260, 300).
  assert.deepEqual(flight(s.panel.host), [`${614 - 260}px`, `${34 - 300}px`]);
});
