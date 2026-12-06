// A reply clip in the transcript (llm-chat.md §14.6): it stands paused on its first frame where a picture would,
// with play/pause left of the scrub bar and the Frame field under it; play runs it muted and looping, the button
// again or a scrub stops it; its buttons and the menu's saves take the current frame, the menu leads with
// Download video and Download current frame (§14.2), Download writes the bytes under §14.3's name, and a clip
// that leaves the transcript lets its player and object URL go.
import { test } from 'node:test';
import assert from 'node:assert';
import { descendants, makeEl, stubDom } from '../../../helpers/chatTranscriptRig.js';
import { byClass, clickItem, itemLabels, makeEl as menuEl, menuOn, wiredRow } from '../../../helpers/chatRowMenuRig.js';

const MP4 = { dataUrl: 'data:video/mp4;base64,AAAAGGZ0eXBpc29t', mediaType: 'video/mp4', width: 64, height: 48 };
const PNG = { dataUrl: 'data:image/png;base64,iVBORw0KGgo=', mediaType: 'image/png', width: 4, height: 3 };
const FRAME = { dataUrl: 'data:image/png;base64,RlJBTUU=', mediaType: 'image/png', width: 64, height: 48 };

// The transcript rig's elements, a <video> and a <canvas> able to do what the clip asks of them.
const clipDom = () => {
  stubDom();
  const made = { videos: [], revoked: [] };
  document.createElement = (tag) => {
    const el = makeEl(tag);
    el.attrs = {};
    el.setAttribute = (k, v) => { el.attrs[k] = String(v); };
    if (tag === 'video') {
      Object.assign(el, { videoWidth: 64, videoHeight: 48, paused: true, readyState: 4, currentTime: 0, isConnected: true, loads: 0,
        getBoundingClientRect: () => ({ width: 64 }),
        pause() { if (!el.paused) { el.paused = true; el.fire('pause'); } },
        play() { el.paused = false; el.fire('play'); return Promise.resolve(); }, load() { el.loads += 1; } });
      el.removeAttribute = (n) => { if (n === 'src') el.src = ''; };
      made.videos.push(el);
    }
    if (tag === 'canvas') Object.assign(el, { getContext: () => ({ drawImage() {} }), toDataURL: () => FRAME.dataUrl });
    return el;
  };
  const revoke = URL.revokeObjectURL;
  URL.revokeObjectURL = (u) => { made.revoked.push(u); revoke(u); };
  return made;
};
const actionsDouble = () => {
  const calls = [];
  return { calls, destinations: () => [{ kind: 'local', address: null, label: 'Locally' }],
    openReplace: (p) => calls.push(['openReplace', p]), saveCopy: (p) => calls.push(['saveCopy', p]),
    saveAs: (p, d, open) => calls.push(['saveAs', p, open]), download: (p) => calls.push(['download', p]) };
};

test('a clip stands paused with play/pause, its scrub bar and Frame field; its buttons take the current frame', async () => {
  const made = clipDom();
  const { renderChatLog } = await import('../../../../js/ui/chat/view.js?clips-render');
  const transcript = makeEl();
  const actions = actionsDouble();
  renderChatLog(transcript, [{ id: 1, role: 'assistant', text: 'A clip.', pictures: [MP4, PNG] }], { pictures: actions });
  const [fig, still] = descendants(transcript).filter((d) => d.classList.contains('chat-reply-picture'));
  assert.ok(fig.classList.contains('chat-reply-clip') && !still.classList.contains('chat-reply-clip'));
  const [video] = made.videos;
  assert.deepStrictEqual([video.muted, video.autoplay, video.paused, video.playsInline, video.src.startsWith('blob:')],
    [true, undefined, true, true, true], 'never moves until asked');
  assert.deepStrictEqual(fig.children.map((c) => c.className), ['chat-reply-picture-img chat-reply-clip-media',
    'clip-scrub-row', 'chat-reply-clip-frame', 'chat-reply-picture-actions']);
  assert.deepStrictEqual(fig.children[1].children.map((c) => c.className), ['btn-icon clip-play', 'oi-scrub']);
  assert.strictEqual(fig.children[2].textContent, 'Frame');
  const buttons = descendants(fig).filter((d) => d.classList.contains('chat-picture-cta'));
  buttons[0].fire('click', {});
  buttons[1].fire('click', {});
  assert.deepStrictEqual(actions.calls, [['openReplace', FRAME], ['saveCopy', FRAME]]);
  descendants(still).find((d) => d.classList.contains('chat-picture-cta')).fire('click', {});
  assert.deepStrictEqual(actions.calls[2], ['openReplace', PNG], 'a picture stays itself');
});

test('play runs muted and looping from the frame on screen; the button again, a scrub or the Frame field stops it', async () => {
  const made = clipDom();
  const { renderChatLog } = await import('../../../../js/ui/chat/view.js?clips-play');
  const transcript = makeEl();
  renderChatLog(transcript, [{ id: 1, role: 'assistant', text: 'A clip.', pictures: [MP4] }], {});
  const [video] = made.videos;
  const fig = descendants(transcript).find((d) => d.classList.contains('chat-reply-clip'));
  const [play, scrub] = fig.children[1].children;
  const field = descendants(fig.children[2]).find((d) => d.tagName === 'INPUT');
  const face = () => [play.attrs['aria-label'], play.innerHTML.includes('ic-pause') ? 'pause' : 'play', video.paused];
  assert.deepStrictEqual(face(), ['Play', 'play', true]);
  video.loop = false;
  play.fire('click', {});
  assert.deepStrictEqual([...face(), video.muted, video.loop], ['Pause', 'pause', false, true, true]);
  play.fire('click', {});
  assert.deepStrictEqual(face(), ['Play', 'play', true], 'the button again stops it');
  video.fire('click', {});
  assert.deepStrictEqual(face(), ['Pause', 'pause', false], 'a click on the clip toggles too');
  scrub.value = '12';
  scrub.fire('input');
  assert.deepStrictEqual([...face(), field.value], ['Play', 'play', true, '12'], 'a scrub stops it on that frame');
  play.fire('click', {});
  field.value = '20';
  field.fire('input');
  assert.deepStrictEqual([...face(), scrub.value], ['Play', 'play', true, '20'], 'so does the Frame field');
  play.fire('click', {});
  assert.strictEqual(video.currentTime, 20 / 30, 'play starts from the frame the field set, the settling seek landed first');
});

test('a clip whose row is replaced lets its video and object URL go', async () => {
  const made = clipDom();
  const { renderChatLog } = await import('../../../../js/ui/chat/view.js?clips-release');
  const transcript = makeEl();
  renderChatLog(transcript, [{ id: 1, role: 'assistant', text: 'A clip.', pictures: [MP4] }], {});
  const [video] = made.videos;
  const url = video.src;
  renderChatLog(transcript, [{ id: 1, role: 'assistant', text: 'A clip.', pictures: [] }], {});
  assert.deepStrictEqual([video.paused, video.src, video.loads, made.revoked], [true, '', 1, [url]]);
});

test('menu model: a clip leads with Download video and Download current frame, then the saves, no separator', async () => {
  stubDom();
  const { chatRowMenuItems } = await import('../../../../js/ui/chat/view.js?clips-model');
  const items = chatRowMenuItems({ role: 'assistant', text: 'x', pictures: [MP4] }, { clip: true });
  assert.deepStrictEqual(items.map((i) => [i.id, i.label]), [['download', 'Download video'], ['download', 'Download current frame'],
    ['save', 'Save image as project'], ['save', 'Save image as project and open'], ['copy', 'Copy message'], ['insert', 'Insert into prompt']]);
});

test('a right-click on a clip: Download video is the clip, Download current frame and the saves its frame', async () => {
  const pictures = actionsDouble();
  const row = { role: 'assistant', text: 'Here.', pictures: [PNG, MP4] };
  const { body, transcript, rowEl } = await wiredRow(row, { pictures }, '-clips-menu');
  const fig = menuEl();
  fig.className = 'chat-reply-picture chat-reply-clip';
  fig.dataset.picture = '1';
  fig._clip = { still: () => FRAME };
  rowEl.appendChild(fig);
  const open = () => { transcript.fire('contextmenu', { target: fig, clientX: 5, clientY: 5, preventDefault() {}, stopPropagation() {} }); return menuOn(body); };
  const menu = open();
  assert.deepStrictEqual(itemLabels(menu).slice(0, 4), ['Download video', 'Download current frame', 'Save image as project', 'Save image as project and open']);
  assert.strictEqual(byClass(menu, 'ctx-sep').length, 0);
  clickItem(menu, 'Download video');
  clickItem(open(), 'Download current frame');
  clickItem(open(), 'Save image as project and open');
  assert.deepStrictEqual(pictures.calls, [['download', MP4], ['download', FRAME], ['saveAs', FRAME, true]]);
});

test('Download writes the bytes as they came under §14.3\'s name and the type\'s extension; a frame is a .png', async () => {
  stubDom();
  const { replyPictureActions } = await import('../../../../js/ui/chat/row/pictureActions.js?clips-download');
  const downloads = [];
  const app = { activeProjectId: 'p1', image: {}, imageBaseName: 'cat', storage: { store: { getMeta: () => ({ name: 'Cat' }) } },
    export: { downloadBlob: (blob, name) => downloads.push([name, blob.type, blob.size]) } };
  const acts = replyPictureActions(app);
  acts.download(MP4);
  acts.download(FRAME);
  acts.download({ ...PNG, dataUrl: 'data:image/jpeg;base64,/9j/', mediaType: 'image/jpeg' });
  assert.deepStrictEqual(downloads.map(([n, t]) => [n, t]), [['Cat (generated).mp4', 'video/mp4'],
    ['Cat (generated).png', 'image/png'], ['Cat (generated).jpg', 'image/jpeg']]);
  assert.strictEqual(downloads[0][2], 12, 'the decoded bytes, not the base64');
});
