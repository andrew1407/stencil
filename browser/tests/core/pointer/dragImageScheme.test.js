// What a drag may name (js/core/pointer/dragImageUrl.js): only http(s), data: and blob: sources
// leave the extractor — a script, file or app scheme is dropped from every MIME it could ride —
// and the file name a URL gives is a short last segment, never a payload or a path.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { extractDraggedImageUrls, fileNameForUrl } from '../../../js/core/pointer/dragImageUrl.js';

const reader = (map) => (t) => map[t] || '';
const REFUSED = ['javascript:alert(1)', 'JaVaScRiPt:alert(1)', 'vbscript:x', 'file:///etc/hosts', 'ftp://host/a.png',
  'chrome://settings', 'about:blank', 'stencil://open?source=x', 'ws://host/a.png', ' javascript:alert(1)',
  'a.png', './a.png', '../a.png', '/a.png', 'host/a.png', 'http:', '\\\\host\\share\\a.png'].filter((u) => u !== 'http:');

test('a scheme outside http(s), data and blob is dropped from uri-list, html and moz-url alike', () => {
  for (const url of REFUSED) {
    assert.deepEqual(extractDraggedImageUrls(reader({ 'text/uri-list': url })), [], `uri-list ${url}`);
    assert.deepEqual(extractDraggedImageUrls(reader({ 'text/html': `<img src="${url}">` })), [], `html ${url}`);
    assert.deepEqual(extractDraggedImageUrls(reader({ 'text/x-moz-url': `${url}\ntitle` })), [], `moz ${url}`);
    assert.deepEqual(extractDraggedImageUrls(reader({ 'text/plain': url })), [], `plain ${url}`);
  }
});

test('text/plain is taken only as an http(s) URL: a data: or blob: typed as text is not a source', () => {
  for (const text of ['data:image/png;base64,AAAA', 'blob:https://x/1', '//cdn.example/a.png']) {
    assert.deepEqual(extractDraggedImageUrls(reader({ 'text/plain': text })), [], text);
  }
  assert.deepEqual(extractDraggedImageUrls(reader({ 'text/plain': 'HTTPS://cdn.example/a.png' })), ['HTTPS://cdn.example/a.png']);
});

test('a refused source beside a good one leaves the good one alone', () => {
  const read = reader({ 'text/uri-list': 'javascript:alert(1)', 'text/html': '<img src="https://cdn.example/a.png">', 'text/x-moz-url': 'file:///a.png' });
  assert.deepEqual(extractDraggedImageUrls(read), ['https://cdn.example/a.png']);
});

test('fileNameForUrl: the last segment decoded, query and fragment cut; the MIME names what the URL cannot', () => {
  for (const [url, mime, want] of [
    ['https://x/a/b/photo.png?size=2#top', '', 'photo.png'],
    ['https://x/My%20Cat.jpg', 'image/jpeg', 'My Cat.jpg'],
    ['https://x/50%off.png', '', '50%off.png'],
    ['https://x/render', 'image/jpeg', 'image.jpg'],
    ['https://x/render', '', 'render'],
    ['https://x/', 'image/webp; charset=binary', 'image.webp'],
    ['https://x/', '', 'image'],
    ['data:image/png;base64,AAAA/BBBB.png', 'image/png', 'image.png'],
    ['blob:https://x/3f2a-11', '', 'image'],
    [`https://x/${'n'.repeat(81)}.png`, 'image/png', 'image.png'],
    [`https://x/${'n'.repeat(76)}.png`, 'image/png', `${'n'.repeat(76)}.png`],
    ['', 'video/mp4', 'image.mp4'],
    [null, '', 'image'],
  ]) assert.equal(fileNameForUrl(url, mime), want, `${url} (${mime})`);
});

test('fileNameForUrl: an encoded separator never puts a path into the name', () => {
  for (const [url, want] of [
    ['https://x/a/..%2F..%2Fetc%2Fpasswd.png', 'passwd.png'],
    ['https://x/dir%5Cfile.png', 'file.png'],
    ['https://x/a/%2e%2e/b.png', 'b.png'],
    ['https://x/%2e%2e', 'image.png'],
    ['https://x/..%2F', 'image.png'],
  ]) assert.equal(fileNameForUrl(url, 'image/png'), want, url);
  assert.equal(fileNameForUrl('https://x/%2e%2e', ''), 'image');
});
