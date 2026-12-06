// What the user reads when a turn lands or fails (llm-contract.md §6.3): the reply plus its
// warnings, and the one table that maps a failed turn to a kind, its text and its card. Pure.

import { LlmError, NO_KEY_TEXT, PROVIDER_LABELS, providerUrl } from '../client.js';
import { isAuthStatus } from '../../core/connection/urlRules.js';

// The visible answer for a finished turn: the reply plus any unknown-op skips
// appended in parentheses (contract §1), then the dropped-pictures line of its own (llm-chat §14). Pure.
export const replyWithWarnings = (entry) => {
  const reply = entry?.reply ?? '';
  const warnings = entry?.warnings || [];
  const text = warnings.length ? `${reply}\n(${warnings.join('; ')})` : reply;
  return entry?.pictureNote ? `${text}\n⚠ ${entry.pictureNote}` : text;
};

// A blank completion (a local model whose context the prompt overran) parses as a chat-only
// turn with an empty reply — say so instead of rendering a blank bubble. A reply of pictures alone is no blank one.
export const EMPTY_REPLY_TEXT = 'The model returned an empty answer — nothing was changed. Retry, or switch to a larger model.';
export const settledReplyText = (entry) => replyWithWarnings(entry).trim() || (entry?.pictures?.length ? '' : EMPTY_REPLY_TEXT);

// An endpoint that ANSWERED with an error (err.answered) is quoted in its own words: the
// endpoint is a label on that reason, not a second sentence (§6.3 "Say the reason once").
export const unreachableText = (settings, err) => {
  if (settings?.provider === 'none') return 'The assistant is turned off — choose a provider to enable it.';
  const name = PROVIDER_LABELS[settings?.provider] || settings?.provider || 'the assistant';
  const url = providerUrl(settings);
  const at = url ? ` at ${url.replace(/^https?:\/\//i, '')}` : '';
  const why = err?.message ?? String(err ?? '');
  if (err?.answered) return `${name}${at}: ${why}`;
  return `Couldn't reach ${name}${at} (${why})`;
};

// `kind`: abort → "Stopped." (no toast); refusal/notice are textual, they ARE the answer;
// expired → card + reconnect; unreachable → card + configure; error → retry. Pure.
export const describeChatError = (err, settings) => {
  if (err?.name === 'AbortError') return { kind: 'abort', text: 'Stopped.' };
  if (err?.busy) return { kind: 'busy', text: err.message };
  const k = err instanceof LlmError ? err.kind : null;
  if (k === 'refusal') return { kind: 'refusal', text: `Refused: ${err.message}` };
  // No anthropic session key (never entered, expired or forgotten): the card asks for it again.
  if (k === 'disabled' && settings?.provider === 'anthropic') {
    const fix = err.message === NO_KEY_TEXT ? ' — enter your key in the assistant settings' : '';
    return { kind: 'unreachable', text: `${PROVIDER_LABELS.anthropic}: ${err.message}${fix}.` };
  }
  if (k === 'truncated' || k === 'disabled') return { kind: 'notice', text: err.message };
  // A collaboration server that REFUSED the bearer token gets its own kind, so the card offers
  // the one thing that helps (reconnect) rather than "configure".
  if (settings?.provider === 'stencil-server' && isAuthStatus(err?.status)) {
    const url = settings.serverUrl || '';
    return {
      kind: 'expired',
      text: `Your session on ${url.replace(/^https?:\/\//i, '') || 'the server'} has expired — `
        + 'reconnect to that server, then send this again.',
      serverUrl: url,
    };
  }
  // 'network' is tagged by the client at the fetch itself; a bare TypeError is NOT assumed to
  // be one — plan execution throws those too (canvas APIs).
  if (k === 'http' || k === 'config' || k === 'network') {
    return { kind: 'unreachable', text: unreachableText(settings, err) };
  }
  return { kind: 'error', text: `Error: ${err?.message ?? err}` };
};

// A turn's outcome shortened for a notification balloon (a turn that lands while
// the surface is closed must not vanish silently — both surfaces toast it).
export const CHAT_TOAST_CHARS = 90;
// A SPOKEN prompt is echoed back far shorter: 90 characters of a dictated paragraph made the
// balloon a wall of text over the canvas (user report).
export const SPOKEN_ECHO_CHARS = 34;
export const truncateForToast = (text, max = CHAT_TOAST_CHARS) =>
  (text.length > max ? `${text.slice(0, max - 1)}…` : text);
// What the "Sent" balloon shows of a spoken prompt: its opening words, on ONE line
// (dictation carries no newlines of its own, but a composer's typed prefix can).
export const spokenEcho = (text) =>
  truncateForToast(String(text ?? '').replace(/\s+/g, ' ').trim(), SPOKEN_ECHO_CHARS);

// Returns null when nothing should be said — an abort is the user's own doing.
export const closedTurnToast = (res) => {
  if (!res || res.kind === 'abort' || res.kind === 'shared') return null;
  if (res.kind === 'busy') return { text: res.text, type: 'info' };
  if (!res.ok) return { text: truncateForToast(`Assistant failed — ${res.error?.message ?? res.text ?? ''}`), type: 'fail' };
  const made = (res.entry?.results?.length || 0) + (res.entry?.pictures?.length || 0);
  const images = made ? ` (${made} image${made === 1 ? '' : 's'})` : '';
  // The reply as the transcript shows it, so a wordless turn says something here too.
  return { text: truncateForToast(`Assistant finished${images} — ${settledReplyText(res.entry)}`), type: 'ok' };
};
