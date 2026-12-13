// Every place the extension's own code can start a network request, counted per file. With
// <all_urls> a bare fetch reaches any address with the user's cookies, so a page-derived URL
// goes through lib/connection/urlGuard.js; a new site is added here with the reason it is safe.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';

const SRC = new URL('../src/', import.meta.url);
const walk = (dir, base = '') => readdirSync(dir, { withFileTypes: true }).flatMap((e) =>
  (e.isDirectory() ? walk(new URL(`${e.name}/`, dir), `${base}${e.name}/`) : e.name.endsWith('.js') ? [base + e.name] : []));
// Code only: a line comment or a block-comment line names fetch freely.
const code = (file) => readFileSync(new URL(file, SRC), 'utf8').split('\n')
  .filter((line) => !/^\s*(\/\/|\/?\*)/.test(line)).map((line) => line.replace(/\s\/\/ .*$/, '')).join('\n');
const sites = (pattern) => Object.fromEntries(walk(SRC).sort()
  .map((file) => [file, (code(file).match(pattern) || []).length]).filter(([, n]) => n));

test('a bare fetch() is called only where the address is the extension\'s own or already guarded', () => {
  assert.deepEqual(sites(/(?<![.\w$])fetch\(/g), {
    'background/frameCapture.js': 2,       // its own tab screenshot; a data URL it built, in the page
    'content/pageKit/scan.js': 1,          // page world, the page's own manifest, same origin only
    'lib/connection/urlGuard.js': 1,       // guardedFetch itself: address check, deadline, no redirects
    'lib/menu/editorLaunch.js': 1,         // a data:image URL, checked on the line above
  });
});

test('the global fetch is handed out by the server and model clients alone', () => {
  assert.deepEqual(sites(/\b(globalThis|window|self)\.fetch\b/g), {
    'lib/connection/rest.js': 1,           // the user's own Stencil servers
    'llm/client.js': 3,                    // the provider the user configured
  });
});

test('no other request primitive is used', () => {
  assert.deepEqual(sites(/\bXMLHttpRequest\b|\bsendBeacon\b|new WebSocket\b|\bEventSource\b|\bimportScripts\b/g), {});
});
