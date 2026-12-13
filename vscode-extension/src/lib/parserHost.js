// Lazy import of ../parser/, memoized — never a rejected one, which would poison every later parse.
// The UTF-8 column helper passes straight through, and so does the lexer: a markdown-it
// highlighter is synchronous, so the preview cannot wait on the import() below.
export { columnIndex } from '../parser/script/types.js';
export { lexScript } from '../parser/script/lexer.js';

let pending = null;

const loadParser = (importer = () => import('../parser/index.js')) => {
  pending ??= importer().catch((error) => { pending = null; throw error; });
  return pending;
};

export { loadParser };
