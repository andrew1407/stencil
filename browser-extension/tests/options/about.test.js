// The settings page's about footer (src/options/about.js): the manifest's version, the ecosystem and
// the source code link with its copy button, under the last card and before the page's script.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { aboutFooter, copyRepoLink, installAboutFooter } from '../../src/options/about.js';

const ABOUT = JSON.parse(readFileSync(new URL('../../../common/config/about.json', import.meta.url), 'utf8'));
const MANIFEST = JSON.parse(readFileSync(new URL('../../manifest.json', import.meta.url), 'utf8'));
const node = (tag) => ({ tag, dataset: {}, children: [], innerHTML: '', append(...xs) { this.children.push(...xs); },
  setAttribute(k, v) { this[k] = v; }, addEventListener(t, fn) { this.on = fn; } });
const fakeDoc = () => {
  const script = node('script');
  const body = { children: [node('div'), script], insertBefore(el, ref) { this.children.splice(this.children.indexOf(ref), 0, el); } };
  return { body, createElement: node, querySelector: (sel) => (sel === 'body > script' ? script : null) };
};

test('the footer reads the bare version, the ecosystem and a source code link', () => {
  const [ver, eco, repo] = aboutFooter(fakeDoc(), MANIFEST.version).children;
  assert.equal(ver.textContent, `v${MANIFEST.version}`);
  assert.equal(eco.textContent, ABOUT.ecosystem);
  const [link, copy] = repo.children;
  assert.equal(link.href, ABOUT.repository);
  assert.equal(link.rel, 'noopener noreferrer');
  assert.equal(link.textContent, 'source code');
  assert.equal(link.dataset.title, undefined, 'the address is never shown, not even as a tooltip');
  assert.equal(copy.type, 'button');
  assert.match(copy.innerHTML, /ic-link-a/);
  assert.equal(typeof copy.on, 'function');
});

test('with no manifest version the footer shows none, never a bare "v"', () => {
  for (const version of ['', undefined]) assert.equal(aboutFooter(fakeDoc(), version).children[0].textContent, '');
});

test('the copy button puts the repository address on the clipboard', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const btn = { dataset: {} };
  const wrote = [];
  assert.equal(await copyRepoLink(btn, { writeText: async (s) => { wrote.push(s); } }), true);
  assert.deepEqual(wrote, [ABOUT.repository]);
  assert.equal(btn.dataset.title, 'Copied');
  t.mock.timers.tick(1500);
  assert.equal(btn.dataset.title, 'Copy source code link');
  assert.equal(await copyRepoLink(btn, { writeText: async () => { throw new Error('denied'); } }), false);
});

test('a second copy restarts the "Copied" time rather than ending it early', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const btn = { dataset: {} };
  const clip = { writeText: async () => {} };
  await copyRepoLink(btn, clip);
  t.mock.timers.tick(1000);
  await copyRepoLink(btn, clip);
  t.mock.timers.tick(1000);
  assert.equal(btn.dataset.title, 'Copied');
  t.mock.timers.tick(500);
  assert.equal(btn.dataset.title, 'Copy source code link');
});

test('it lands after the last card, before the page script', () => {
  const doc = fakeDoc();
  const foot = installAboutFooter(doc, '9.9.9');
  assert.equal(doc.body.children.indexOf(foot), 1);
  assert.equal(doc.body.children[2].tag, 'script');
});
