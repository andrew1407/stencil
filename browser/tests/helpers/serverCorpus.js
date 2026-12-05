// The shared server corpus (common/fixtures/server/, its _schema.md) as an injected fetch: each step's
// request is held to what the client sent, then answered with the step's response.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const read = (name) => JSON.parse(readFileSync(new URL(`../../../common/fixtures/server/${name}`, import.meta.url), 'utf8'));
export const EXCHANGES = read('exchanges.json');
export const FEED = read('feed.json');
export const BASE = 'http://corpus.test';

const caseNamed = (name) => EXCHANGES.cases.find((c) => c.name === name) ?? assert.fail(`no exchange case ${name}`);
export const stepsOf = (...names) => names.flatMap((n) => caseNamed(n).steps);
export const answerOf = (name, i = 0) => caseNamed(name).steps[i].response;

const bearer = (auth) => ({ admin: EXCHANGES.admin, wrong: 'tok-wrong' })[auth] ?? EXCHANGES.token;
const lower = (headers) => Object.fromEntries(
  (headers instanceof Headers ? [...headers] : Object.entries(headers ?? {})).map(([k, v]) => [k.toLowerCase(), v]));
const bytesOf = async (body) => {
  if (body instanceof Blob) return new Uint8Array(await body.arrayBuffer());
  if (typeof body === 'string') return new TextEncoder().encode(body);
  return new Uint8Array(body.buffer ?? body, body.byteOffset ?? 0, body.byteLength);
};

// A fetch that plays `steps` in order; `done()` proves the client asked every one.
export const corpusFetch = (steps) => {
  const queue = [...steps];
  const fetchImpl = async (url, init = {}) => {
    const step = queue.shift() ?? assert.fail(`unexpected ${init.method} ${url}`);
    const { request: r, response: a } = step;
    const u = new URL(url);
    const at = `${r.method} ${r.path}`;
    assert.equal(init.method ?? 'GET', r.method, at);
    assert.equal(u.origin + u.pathname, BASE + r.path, at);
    assert.deepEqual(Object.fromEntries(u.searchParams), r.query ?? {}, at);
    const h = lower(init.headers);
    if (r.auth !== 'none') assert.equal(h.authorization, 'Bearer ' + bearer(r.auth), at);
    for (const [k, v] of Object.entries(r.headers ?? {})) assert.equal(h[k], v, at);
    if (r.json !== undefined) assert.deepEqual(JSON.parse(init.body), r.json, at);
    else if (r.bodyHex !== undefined) assert.equal(Buffer.from(await bytesOf(init.body)).toString('hex'), r.bodyHex, at);
    else assert.equal(init.body ?? null, null, at);
    const body = a.json !== undefined ? JSON.stringify(a.json) : a.bodyHex !== undefined ? Buffer.from(a.bodyHex, 'hex') : null;
    const headers = { ...(a.json !== undefined ? { 'content-type': 'application/json' } : {}), ...a.headers };
    return new Response(body, { status: a.status, headers });
  };
  return { fetchImpl, done: () => assert.deepEqual(queue.map((s) => s.request.path), [], 'steps the client never asked') };
};

// Every case is walked (a key of `ops`, `+`-joined when one call spans several) or named as not made.
export const assertPlaced = (ops, notMade) => {
  const placed = new Set([...Object.keys(ops).flatMap((k) => k.split('+')), ...Object.keys(notMade)]);
  assert.deepEqual([...placed].sort(), EXCHANGES.cases.map((c) => c.name).sort());
};

// Rejects with the corpus answer's status, as every client error carries it.
export const rejectsWith = async (promise, name) =>
  assert.rejects(promise, (err) => { assert.equal(err.status, answerOf(name).status); return true; });
