// The about footer (ui/about/footer.js): the version is APP_VERSION (config/appVersion.js, held to
// browser/package.json by tools/repo/versions.mjs), the ecosystem and the repository come from
// common/config/about.json, and both windows end their scrolling list with it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import ABOUT from '../../../common/config/about.json' with { type: 'json' };
import { aboutFooterHtml, copyRepoLink, wireAboutFooter } from '../../js/ui/about/footer.js';
import { APP_VERSION } from '../../js/config/appVersion.js';

test('the footer reads the bare version, the ecosystem and a source code link', () => {
  const html = aboutFooterHtml();
  const order = ['app-about-version', 'app-about-eco', 'app-about-repo'].map((c) => html.indexOf(`class="${c}"`));
  assert.ok(order.every((i, n) => i > 0 && (n === 0 || i > order[n - 1])), 'version, ecosystem, then the link');
  assert.match(html, new RegExp(`class="app-about-version">v${APP_VERSION.replace(/\./g, '\\.')}<`));
  assert.match(html, new RegExp(`class="app-about-eco">${ABOUT.ecosystem}<`));
  assert.match(html, new RegExp(`href="${ABOUT.repository}" target="_blank" rel="noopener noreferrer"[^>]*>source code</a>`));
  assert.doesNotMatch(html, />github\.com|data-title="https/, 'the address is never shown, not even as a tooltip');
  assert.match(html, /<button type="button" class="app-about-copy" aria-label="Copy source code link"/);
});

test('the copy button puts the repository address on the clipboard', async () => {
  const wrote = [];
  const said = [];
  const say = (text, kind) => said.push(kind);
  assert.equal(await copyRepoLink({ writeText: async (t) => { wrote.push(t); } }, say), true);
  assert.deepEqual(wrote, [ABOUT.repository]);
  assert.equal(await copyRepoLink({ writeText: async () => { throw new Error('denied'); } }, say), false);
  assert.deepEqual(said, ['ok', 'fail']);
});

test('the copy wiring is one delegated listener, given back by its unwiring', () => {
  const live = new Set();
  const root = { addEventListener: (_t, fn) => live.add(fn), removeEventListener: (_t, fn) => live.delete(fn) };
  const off = wireAboutFooter(root);
  assert.equal(live.size, 1);
  off();
  assert.equal(live.size, 0);
});

test('the Keyboard Shortcuts and Controls Info lists each end with the footer, inside the scroll', async () => {
  const { StencilSettingsModal } = await import('../../js/ui/settings/modal.js');
  const { StencilInfoModal } = await import('../../js/ui/meta/infoModal.js');
  for (const M of [StencilSettingsModal, StencilInfoModal]) {
    const inner = M.inner();
    const body = inner.indexOf('class="settings-body about-scroll"');
    assert.ok(body > 0, `${M.name} scrolls its list in an about-scroll body`);
    const foot = inner.indexOf('class="app-about"');
    assert.ok(foot > body, `${M.name} puts the footer in the body`);
    assert.doesNotMatch(inner.slice(foot), /class="(settings-body|hotkey-|info-)/, `${M.name} lists nothing after it`);
  }
});
