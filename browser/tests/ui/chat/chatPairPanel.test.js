// The chat panel under a shared chat (contracts/pair §6c): a paired guest's turn on the host shows Stop and the
// panel's Stop ends it; a picture the guest no longer holds turns its place empty; and Configure provider, while a
// host's assistant answers here, says why it does not open.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { descendants, makeEl, stubDom } from '../../helpers/chatTranscriptRig.js';
import { resetChatLog, runLoggedChatTurn } from '../../../js/llm/chat/session.js';
import { setSharedAssistant } from '../../../js/llm/chat/hostAssistant.js';

stubDom();
const toasts = [];
const opened = [];
document.getElementById = (id) => ({ 'notify-balloon': { notify: (msg) => toasts.push(msg) },
  'chat-settings-overlay': { __stencilModal: { open: (r) => opened.push(r) } } })[id] ?? null;
const { createPanelTurn } = await import('../../../js/ui/chat/panel/turn.js');
const { renderChatLog } = await import('../../../js/ui/chat/transcript.js');
const { chatConfigureButton } = await import('../../../js/ui/chat/row/chatCards.js');

test('a guest\'s turn on the host turns the send button to Stop, and the panel\'s Stop ends it', async () => {
  resetChatLog();
  let controls = 0;
  const turn = createPanelTurn({ transcript: makeEl(), ctrl: () => null, panelIsOpen: () => true, setOpen() {}, markChatBusy() {},
    refreshStatus() {}, renderAttachments() {}, updateControls: () => { controls += 1; } });
  assert.equal(turn.abort(), false, 'nothing to stop');
  const guestModel = { busy: false, send: (text, { signal }) => new Promise((resolve, reject) => {
    signal.addEventListener('abort', () => reject(Object.assign(new Error('stopped'), { name: 'AbortError' })));
  }) };
  const running = runLoggedChatTurn(guestModel, 'their words', { by: 'Ann' });
  assert.equal(turn.isSending, false, 'not this panel\'s own send');
  assert.equal(turn.stoppable, true);
  assert.equal(controls, 1, 'the button repainted as the turn began');
  assert.equal(turn.abort(), true);
  const res = await running;
  assert.equal(res.kind, 'abort');
  assert.equal(turn.stoppable, false);
  assert.equal(controls, 2, 'and again as it ended');
});

const strip = (t, id) => t.querySelector(`[data-row="${id}-attachments"]`);
const PIC = 'data:image/png;base64,AAAA';

test('a shown picture that became gone rebuilds its strip with the place empty; an unchanged repaint rebuilds nothing', () => {
  const transcript = makeEl();
  const log = [{ id: 1, role: 'user', text: 'look', attachments: [{ name: 'picture 1', kind: 'image', dataUrl: PIC }] }];
  renderChatLog(transcript, log, {});
  const first = strip(transcript, 1);
  renderChatLog(transcript, log, {});
  assert.equal(strip(transcript, 1), first, 'the same strip: no thumbnail reload');
  log[0] = { ...log[0], attachments: [{ name: 'The host no longer holds this picture.', kind: 'image', dataUrl: '', gone: true }] };
  renderChatLog(transcript, log, {});
  const now = strip(transcript, 1);
  assert.notEqual(now, first);
  assert.equal(first.parentNode, null, 'the old one, and its picture, left the transcript');
  assert.ok(descendants(now).some((d) => d.classList.contains('chat-picture-gone')));
  assert.ok(!descendants(now).some((d) => d.tagName === 'IMG'));
});

test('Configure provider, while a paired host\'s assistant answers here, says why and opens nothing', () => {
  toasts.length = 0;
  opened.length = 0;
  setSharedAssistant({ host: 'Studio', ok: true });
  const btn = chatConfigureButton();
  btn.getBoundingClientRect = () => ({ left: 1 });
  btn.fire('click');
  assert.deepEqual(opened, []);
  assert.match(toasts.at(-1), /^Studio shares its assistant chat/);
  setSharedAssistant(null);
  btn.fire('click');
  assert.equal(opened.length, 1, 'its own again, it opens');
});
