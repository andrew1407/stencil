// manifest.json's two security surfaces: the extension-pages CSP, and how much of the
// extension a WEB PAGE may load. Only pages a page context actually navigates to belong
// in web_accessible_resources — everything listed there is reachable (and fingerprintable)
// from any site the user visits.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync } from 'node:fs';

const here = (rel) => new URL(rel, import.meta.url);
const MANIFEST = JSON.parse(readFileSync(here('../manifest.json'), 'utf8'));
const war = MANIFEST.web_accessible_resources;
const exposed = war.flatMap((e) => e.resources);

const csp = MANIFEST.content_security_policy.extension_pages;
const directives = Object.fromEntries(csp.split(';').map((d) => d.trim()).filter(Boolean)
  .map((d) => { const [name, ...values] = d.split(/\s+/); return [name, values]; }));

test('extension pages declare a CSP, and it grants no script escape', () => {
  assert.deepEqual(directives['script-src'], ["'self'"]);
  assert.deepEqual(directives['object-src'], ["'none'"]);
  assert.deepEqual(directives['base-uri'], ["'none'"]);   // no injected <base> re-points a relative URL
  for (const escape of ["'unsafe-eval'", "'unsafe-inline'", 'wasm-unsafe-eval', '*', 'https:']) {
    assert.ok(!directives['script-src'].includes(escape), `script-src must not grant ${escape}`);
  }
  // The popup lists page images by URL and talks to user-configured LLM endpoints.
  assert.ok(directives['style-src'].includes("'unsafe-inline'"));
  for (const s of ['data:', 'blob:', 'https:']) assert.ok(directives['img-src'].includes(s), `img-src ${s}`);
  for (const s of ['https:', 'wss:']) assert.ok(directives['connect-src'].includes(s), `connect-src ${s}`);
});

// What the extension may do and where its scripts run, whole: a widened grant, a new key or a
// loosened directive changes this file's expectation in the same change, where a review sees it.
test('the grants, the content script and the CSP are exactly these', () => {
  assert.deepEqual(MANIFEST.permissions,
    ['activeTab', 'scripting', 'downloads', 'contextMenus', 'storage', 'tabs', 'sidePanel', 'offscreen', 'clipboardWrite']);
  assert.deepEqual(MANIFEST.host_permissions, ['<all_urls>']);
  assert.deepEqual(MANIFEST.content_scripts, [{
    matches: ['<all_urls>'], run_at: 'document_idle', all_frames: true,
    js: ['src/content/orphan.js', 'src/content/pageKit/kit.js', 'src/content/ctxResolve.js', 'src/content/ctxTarget.js'],
  }]);
  assert.deepEqual(MANIFEST.content_security_policy, { extension_pages: "script-src 'self'; object-src 'none'; base-uri 'none'; "
    + "style-src 'self' 'unsafe-inline'; img-src 'self' data: blob: https: http:; media-src 'self' data: blob: https: http:; "
    + "font-src 'self' data:; connect-src 'self' data: blob: https: http: wss: ws:" });
  assert.deepEqual(MANIFEST.background, { service_worker: 'src/background/background.js', type: 'module' });
  assert.deepEqual(war.map((e) => e.matches), [['<all_urls>']]);
  // No key that widens reach: optional grants, outside callers, a sandbox, a remote update or sign-in.
  assert.deepEqual(Object.keys(MANIFEST).sort(), ['action', 'background', 'content_scripts', 'content_security_policy',
    'description', 'devtools_page', 'host_permissions', 'icons', 'manifest_version', 'name', 'options_page', 'permissions',
    'side_panel', 'version', 'web_accessible_resources']);
  assert.equal(MANIFEST.manifest_version, 3);
});

// The only page a web page ever loads from this extension is the quick-crop modal; its own
// subresources load from the chrome-extension:// document, so they need no entry.
test('web_accessible_resources exposes only the in-page crop modal', () => {
  assert.deepEqual(exposed, ['src/crop/crop.html']);
});

// NEGATIVE: the library, the icons and the other extension pages must NOT be reachable
// from a page. src/lib/* alone was 70-odd modules any site could pull and fingerprint.
test('nothing else in the extension is web-reachable', () => {
  const wide = ['src/lib/*', 'src/lib/', 'icons/*', 'src/crop/*', 'src/popup/', 'src/options/', '*'];
  for (const pat of wide) assert.ok(!exposed.includes(pat), `${pat} must not be web-accessible`);
  // lib/ holds its modules in feature folders, so the walk is recursive.
  const walkJs = (dir, base = '') => readdirSync(dir, { withFileTypes: true }).flatMap((e) =>
    (e.isDirectory() ? walkJs(new URL(`${e.name}/`, dir), `${base}${e.name}/`)
                     : (e.name.endsWith('.js') ? [base + e.name] : [])));
  const libModules = walkJs(new URL('../src/lib/', import.meta.url));
  assert.ok(libModules.length > 20);
  for (const f of libModules) {
    assert.ok(!exposed.some((r) => r === `src/lib/${f}` || r.startsWith('src/lib/')), `src/lib/${f} is exposed`);
  }
});

// Anything a page CAN load has to be something a page is meant to load: every entry must
// be a real file, and the only chrome.runtime.getURL() targets are the two extension pages.
test('every exposed resource exists, and the getURL targets are accounted for', () => {
  for (const rel of exposed) assert.ok(readFileSync(here(`../${rel}`), 'utf8').length, rel);
  const stencil = readFileSync(here('../src/lib/stencil.js'), 'utf8');
  assert.ok(stencil.includes("chrome.runtime.getURL('src/crop/crop.html')"));
});
