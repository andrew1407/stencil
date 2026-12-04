// Where the transcript stands while the panel is shut: its end, or the place the reader scrolled up to. A shut
// (display:none) transcript reads scrollTop 0, so the opening puts the place back before its motion photographs it.
import { nearEnd } from '../transcript.js';

// Returns `restore`, run once the panel is laid out again (its open class on) and before its entrance plays.
export function wireScrollMemory(transcript) {
  let atEnd = true, top = 0;
  transcript.addEventListener('scroll', () => {
    if (!(transcript.clientHeight > 0)) return;
    top = transcript.scrollTop;
    atEnd = nearEnd(transcript);
  }, { passive: true });
  return () => { transcript.scrollTop = atEnd ? transcript.scrollHeight : top; };
}
