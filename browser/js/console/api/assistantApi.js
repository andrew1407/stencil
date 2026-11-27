// ── window.stencil's assistant half — llm / prompt / chat ────────────────────
// Settings share the gear dialog's store (llm-contract.md §5) and the chat members
// delegate to the panel's own scripting surface, so UI and scripting never diverge.
import { loadLlmSettings, saveLlmSettings, PROVIDERS, withProvider, URL_KEYS, isHttpUrl } from '../../llm/settings.js';
import { readSessionKey, setSessionKey, forgetSessionKey } from '../../llm/sessionKey.js';
import {
  chatSide, setChatSide, applyChatSide, CHAT_SIDE_SWAPPED,
} from '../../ui/chat/layoutPrefs.js';
import { publish, EVENTS } from '../../eventBus/appBus.js';
import { str } from '../coerce.js';
import { cliModeGate } from '../shell/gate.js';
import { assistantLock } from '../../llm/chat/hostAssistant.js';

const originOf = (url) => { try { return new URL(url).origin; } catch { return ''; } };
// While a paired host's assistant answers here (contracts/pair §6c), its settings are not this editor's.
const unlocked = () => { if (assistantLock()) throw new Error(`stencil: ${assistantLock()}`); return loadLlmSettings(); };

export const createAssistantApi = ({ app, guard }) => {
  let stencil;   // the frozen facade, handed over by setFacade after the guard

  // Validate + persist a partial LLM-settings update through the SAME store the
  // assistant's gear dialog uses (settings.js), so UI and scripting stay in sync.
  const applyLlmSetup = (opts = {}) => {
    const cur = unlocked();
    let next = { ...cur };
    if (opts.provider != null) {
      const p = str(opts.provider).trim();
      if (!PROVIDERS.includes(p)) throw new Error(`Unknown LLM provider "${opts.provider}" — one of ${PROVIDERS.join(', ')}`);
      // Switching providers refills the default base URL unless the user overrode it
      // (withProvider — the settings modal's rule); an explicit baseUrl still wins.
      if (p !== cur.provider) next = withProvider(next, p);
    }
    for (const k of URL_KEYS) {
      if (opts[k] != null) {
        const v = str(opts[k]).trim();
        if (v && !isHttpUrl(v)) throw new Error(`${k} must be an http(s) URL`);
        next[k] = v;
      }
    }
    if (opts.model != null) next.model = str(opts.model).trim();
    // A key belongs to the base URL it was given for (llm-providers.md §5): a moved origin drops it.
    // stencil-server's serverUrl carries no key; its bearer is bound to that URL.
    if (opts.apiKey == null && originOf(next.baseUrl) !== originOf(cur.baseUrl)) {
      next.apiKey = '';
      forgetSessionKey();
    }
    if (opts.apiKey != null) {
      // The anthropic key is this tab's session key (llm-providers.md §5): held, never saved.
      if (next.provider !== 'anthropic') next.apiKey = str(opts.apiKey);
      else if (!setSessionKey(opts.apiKey) && str(opts.apiKey).trim()) {
        throw new Error('This browser refuses session storage here, so the key cannot be kept');
      }
    }
    saveLlmSettings(next);
    // Same live-refresh signal the settings modal fires (panel re-probes status).
    publish(EVENTS.llmSettingsChanged);
    return next;
  };

  // The chat panel registers its scripting surface as app.chat when it wires.
  const chatPanel = () => {
    if (!app.chat) throw new Error('Chat panel not ready — the editor UI has not wired yet');
    return app.chat;
  };

  // "Swap message sides" (layoutPrefs.js) is deliberately NOT persisted. Both
  // transcripts share the one preference, so restamp whichever is mounted.
  const applyChatSideEverywhere = (side) => {
    if (typeof document === 'undefined') return;
    applyChatSide(document.getElementById('chat-transcript'), side);
    applyChatSide(document.getElementById('ctx-assist-transcript'), side);
  };

  const api = {
    // Assistant settings mirror the gear dialog (llm-contract.md §5) and share its store,
    // so UI and scripting stay in sync.
    get llm() {
      return guard({
        get provider() { return loadLlmSettings().provider; },
        set provider(v) { applyLlmSetup({ provider: v }); },
        get baseUrl() { return loadLlmSettings().baseUrl; },
        set baseUrl(v) { applyLlmSetup({ baseUrl: v }); },
        get model() { return loadLlmSettings().model; },
        set model(v) { applyLlmSetup({ model: v }); },
        // Write-only for anthropic: a held session key reads back redacted, never as itself.
        get apiKey() {
          const s = loadLlmSettings();
          return s.provider !== 'anthropic' ? s.apiKey : readSessionKey() ? '[redacted]' : '';
        },
        set apiKey(v) { applyLlmSetup({ apiKey: v }); },
        get keyExpiresAt() { return readSessionKey()?.expiresAt || 0; },
        forgetKey() {
          unlocked(); forgetSessionKey();
          publish(EVENTS.llmSettingsChanged);
          return stencil;
        },
        get serverUrl() { return loadLlmSettings().serverUrl; },
        set serverUrl(v) { applyLlmSetup({ serverUrl: v }); },
        // Partial update in one call; unknown providers / non-http(s) URLs throw.
        setup(opts = {}) { applyLlmSetup(opts); return stencil; },
      });
    },
    prompt(text, { images = [] } = {}) {
      return chatPanel().prompt(str(text), Array.isArray(images) ? images : [images]);
    },
    // Chat panel control — the same code paths as the panel's own buttons.
    get chat() {
      return guard({
        open() { cliModeGate('the chat'); chatPanel().open(); return stencil; },
        close() { chatPanel().close(); return stencil; },
        dock(mode) { cliModeGate('the chat'); chatPanel().dock(mode); return stencil; },
        get isOpen() { return !!app.chat && app.chat.isOpen(); },
        // The settled transcript (contract §12.1 display form): [{ role, text }]
        // copies — no raw model JSON, no error cards, no in-flight row.
        get history() { return chatPanel().history(); },
        // Stop the in-flight turn (the Stop button's path). True when a turn
        // was actually running.
        abort() { return chatPanel().abort(); },
        // Fresh conversation — the trash button's exact path (history, queued
        // attachments, transcript, and the §12 persisted copy). Throws mid-turn.
        clear() { chatPanel().clear(); return stencil; },
        get isSending() { return !!app.chat && app.chat.isSending; },
        // Which side chat bubbles draw on. Scoped to THIS tab's session — never persisted
        // (layoutPrefs.js).
        get swapSides() { return chatSide() === CHAT_SIDE_SWAPPED; },
        set swapSides(v) {
          setChatSide(v ? CHAT_SIDE_SWAPPED : 'normal');
          applyChatSideEverywhere();
        },
        // Dictation into the panel's composer — the mic face (the "…" item, a
        // double-click or a hold on Send). Turning it on stops the hands-free voice chat.
        get voiceInput() { return !!app.chat && app.chat.voiceInput; },
        set voiceInput(v) { if (v) cliModeGate('voice input'); chatPanel().setVoiceInput(!!v); },
      });
    },
  };

  return { api, setFacade: (f) => { stencil = f; } };
};
