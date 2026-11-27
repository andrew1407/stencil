// Random ids from crypto.getRandomValues: `n` characters of a–z0–9 (each equally likely), and `bytes`
// bytes as lowercase hex — a pairing's link and picture ids, tokens and client ids (contracts/pair §5–§6).
const CHARS = 'abcdefghijklmnopqrstuvwxyz0123456789';
const FAIR = 252;   // the largest multiple of 36 a byte reaches: a byte at or past it is drawn again

export const randomChars = (n) => {
  let out = '';
  while (out.length < n) for (const b of crypto.getRandomValues(new Uint8Array(n))) if (b < FAIR && out.length < n) out += CHARS[b % 36];
  return out;
};

// Bytes (a buffer or a view) as lowercase hex.
export const hexOf = (bytes) => [...new Uint8Array(bytes.buffer ?? bytes, bytes.byteOffset ?? 0, bytes.byteLength)].map((b) => b.toString(16).padStart(2, '0')).join('');
export const randomHex = (bytes) => hexOf(crypto.getRandomValues(new Uint8Array(bytes)));
