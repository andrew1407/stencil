// The doubles behind tests/llm/chat/chatPersistence*.test.js: the chat store (an async Map, seeded or
// empty, that records every write so a case can assert the muted-restore rule: a restore never
// writes back what it just read), a connected server and the app persistence reads.

export const makeStore = (seed = {}) => {
  const m = new Map(Object.entries(seed));
  const calls = { save: [], remove: [], clear: 0 };
  return {
    _map: m,
    calls,
    async load(id) { return m.get(String(id)) || null; },
    async save(id, doc) { calls.save.push(String(id)); m.set(String(id), doc); return true; },
    async remove(id) { calls.remove.push(String(id)); m.delete(String(id)); },
    async clear() { calls.clear++; m.clear(); },
  };
};

// A connected server: records file calls, serves `chatDocJson` as the project's chat (none: a 404).
export const makeConn = (chatDocJson = null) => {
  const conn = {
    putFile: async (id, kind, bytes, opts) => { conn.puts.push({ id, kind, bytes, opts }); },
    deleteFile: async (id, kind) => { conn.deletes.push({ id, kind }); },
    fetchFile: async (id, kind) => {
      conn.fetches.push({ id, kind });
      if (chatDocJson == null) { const e = new Error('HTTP 404'); e.status = 404; throw e; }
      return { text: async () => chatDocJson };
    },
    puts: [], deletes: [], fetches: [],
  };
  return conn;
};

// The app persistence reads: its storage, and the connection `connNow()` gives for http://srv:8090.
export const makePersistApp = ({ activeId = 'p_a', temporary = false, incognito = false, meta = {} } = {}, connNow = () => null) => ({
  storage: {
    activeId, temporary, incognito,
    store: { getMeta: (id) => meta[id] || null },
  },
  connections: { get: (url) => (url === 'http://srv:8090' ? connNow() : null) },
});

export const enabledSettings = () => ({ saveChats: true });
export const disabledSettings = () => ({ saveChats: false });
