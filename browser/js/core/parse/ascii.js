// ASCII text folds, the twin of core/text.hpp: the core lowers A-Z only and trims and splits on
// ' \t\n\v\f\r' only, where toLowerCase() also folds U+212A KELVIN SIGN and trim() and /\s/
// also take U+00A0, U+2028 and kin.

export const isAsciiSpace = (c) =>
  c === ' ' || c === '\t' || c === '\n' || c === '\r' || c === '\f' || c === '\v';

export const asciiLower = (s) => String(s).replace(/[A-Z]+/g, (m) => m.toLowerCase());

export const asciiTrim = (s) => {
  const t = String(s);
  let a = 0;
  let b = t.length;
  while (a < b && isAsciiSpace(t[a])) a += 1;
  while (b > a && isAsciiSpace(t[b - 1])) b -= 1;
  return t.slice(a, b);
};

// The non-empty runs between ASCII whitespace.
export const asciiWords = (s) => String(s).split(/[ \t\n\v\f\r]+/).filter(Boolean);

export const isAsciiBlank = (s) => asciiTrim(s ?? '') === '';
