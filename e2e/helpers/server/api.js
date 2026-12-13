// REST helpers for the Go collaboration server, mirroring server/internal/protocol.
// Used by the fullstack + server-protocol suites. Auth: POST /auth/token is always
// admin-gated; the harness starts compose with ADMIN_TOKEN (default 'e2e-admin', see
// compose/setup.js) and sends it here. E2E_SKIP_COMPOSE users must export ADMIN_TOKEN
// matching their server. Every other route wants `Authorization: Bearer`.
export const SERVER_URL = process.env.SERVER_URL || 'http://localhost:8090';
export const SERVER_WS = SERVER_URL.replace(/^http/, 'ws') + '/ws';
export const SERVER_TCP_PORT = Number(process.env.SERVER_TCP_PORT) || 8091;

// The stack-dependent projects self-skip unless the backing stack was brought up.
export const stackEnabled = process.env.E2E_STACK === '1';

// An LLM spec on a server without the LLM env is a reported skip; E2E_REQUIRE_LLM=1 fails it
// instead. Called inside the test, with what `GET /llm/info` said.
export const needsLlm = (test, enabled) => {
  if (enabled) return;
  const why = 'server is running without the LLM env (helpers/compose/llm.yml not applied — e.g. E2E_SKIP_COMPOSE=1)';
  if (process.env.E2E_REQUIRE_LLM) throw new Error(`E2E_REQUIRE_LLM is set and the ${why}`);
  test.skip(true, why);
};

// Issue a session token. `request` is Playwright's APIRequestContext.
export async function issueToken(request, label = 'e2e') {
  const res = await request.post(`${SERVER_URL}/auth/token`, {
    headers: { 'X-Admin-Token': process.env.ADMIN_TOKEN || 'e2e-admin' },
    data: { label },
  });
  if (!res.ok()) throw new Error(`issueToken failed: ${res.status()} ${await res.text()}`);
  const body = await res.json();
  return body.token; // { token, expiresAt }
}

export const bearer = (token) => ({ Authorization: `Bearer ${token}` });

// The server requires every project to declare an image, so hasImage defaults true; callers
// may override it.
export async function createProject(request, token, body = {}) {
  const data = { hasImage: true, ...body };
  const res = await request.post(`${SERVER_URL}/projects`, { headers: bearer(token), data });
  if (res.status() !== 201) throw new Error(`createProject: ${res.status()} ${await res.text()}`);
  return res.json();
}

// The whole list: a page stops at PROJECTS_PAGE_SIZE, so follow nextCursor to the end.
export async function listProjects(request, token) {
  const all = [];
  for (let after = ''; ;) {
    const query = after ? `?after=${encodeURIComponent(after)}` : '';
    const res = await request.get(`${SERVER_URL}/projects${query}`, { headers: bearer(token) });
    if (!res.ok()) throw new Error(`listProjects: ${res.status()}`);
    const page = await res.json();
    all.push(...page.projects);
    if (!page.nextCursor) return all;
    after = page.nextCursor;
  }
}
