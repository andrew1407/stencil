// The §10 user-echo guard's reading of a conversation (llm-profiles.md): a URL is the user's own only where
// it stands as a whole word of a turn they typed. Vectors: common/fixtures/llm/userEcho.
// Byte-pinned to browser-extension/src/llm/plan/userEcho.js.

const SEPARATES = ' \t\n\r\v\f<>"\'`';
const OPENS = '([{';
const CLOSES = ')]}.,;:!?';

// `value` starts the text or follows a separator, opening brackets between them or not; after any closing
// brackets and sentence punctuation comes a separator or the end — never more of a longer URL or host.
export const writtenAsWord = (text, value) => {
  if (typeof text !== 'string' || typeof value !== 'string' || !value) return false;
  for (let at = text.indexOf(value); at >= 0; at = text.indexOf(value, at + 1)) {
    let open = at;
    while (open > 0 && OPENS.includes(text[open - 1])) open--;
    let close = at + value.length;
    while (close < text.length && CLOSES.includes(text[close])) close++;
    const starts = open === 0 || SEPARATES.includes(text[open - 1]);
    if (starts && (close === text.length || SEPARATES.includes(text[close]))) return true;
  }
  return false;
};

// A turn the user typed in this session: not the assistant's, a paired peer's, a note the surface wrote, one
// restored from a saved chat, or a `card` answer — the labels of `ask` options picked, which the model wrote.
export const typedByUser = (m) => m?.role === 'user' && !m.peer && !m.note && !m.restored && !m.card;

// `typed` is the user's own words where the surface appended its own to the turn's text.
export const urlEchoedByUser = (history, url) => (history || [])
  .some((m) => typedByUser(m) && writtenAsWord(typeof m.typed === 'string' ? m.typed : m.text, url));
