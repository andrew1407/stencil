// The shared assistant chat (contracts/pair §6c) over a peer of helpers/pairing/peers.js: a host takes its
// assistant from the harness's stub and shares its chat; a guest hears that, sends a message, and reads the
// transcript back, each row `by: text` for a person and the bare text for the assistant. `heard` is the
// host's side: its transcript holds the guest's words and the answer (a console, which keeps no transcript
// of its own, says who asked and prints the answer). A console acts on its pairing at each prompt, so
// `nudge` gives it one; the other apps need none.
import { chatRows, openChatPanel, seedLlmSettings, sendChat } from '../chat.js';

// A console's assistant is set at its start, from its environment (openPeers' `env`).
export const stubEnv = (url) => ({ STENCIL_LLM_PROVIDER: 'openai-compat', STENCIL_LLM_BASE_URL: url, STENCIL_LLM_MODEL: 'e2e-model' });

const shows = (rows, text, answer) => rows.length === 2 && /\S: /.test(rows[0]) && rows[0].endsWith(`: ${text}`) && rows[1] === answer;

const browserChat = ({ page }) => {
  const rows = async () => {
    if (!(await page.locator('#chat-panel.chat-open').count())) await openChatPanel(page);
    return chatRows(page);
  };
  return {
    useAssistant: (url) => seedLlmSettings(page, url),
    share: () => page.evaluate(() => { window.stencil.pair.shareChat = true; }),
    // A guest's own assistant settings lock while the host's chat stands in (pair-chat.spec.js).
    hearsShare: () => page.evaluate(() => document.getElementById('chat-settings-btn')?.disabled === true),
    say: async (text) => { await rows(); await sendChat(page, text); },
    rows,
    heard: async (text, answer) => shows(await rows(), text, answer),
    nudge: async () => {},
  };
};

const desktopChat = ({ driver }) => {
  const rows = async () => (await driver.ask({ cmd: 'transcript' })).rows;
  return {
    useAssistant: (url) => driver.ask({ cmd: 'llm', url }),
    share: () => driver.ask({ cmd: 'chatShare', on: true }),
    // The driver reports no such state; the guest's transcript coming back is what proves it heard.
    hearsShare: async () => true,
    say: (text) => driver.ask({ cmd: 'chat', text }),
    rows,
    heard: async (text, answer) => shows(await rows(), text, answer),
    nudge: async () => {},
  };
};

const cliChat = ({ console: c }) => {
  // What the host's chat printed at the guest, each after the prompt line it clears: `  by: text`, `  assistant: text`.
  const rows = async () => {
    c.send('/pair status');
    return [...c.out.matchAll(/(?:^|\r\x1b\[K) {2}([^\n:]+): ([^\n]*)$/gm)].map(([, by, text]) => (by === 'assistant' ? text : `${by}: ${text}`));
  };
  return {
    useAssistant: async () => {},
    share: async () => {
      const from = c.mark();
      c.send('/pair chat on');
      await c.until(/sharing the assistant chat: on/, { nudge: false, from });
    },
    hearsShare: async () => { c.send('/pair status'); return /shares its assistant chat — your prompts go to its assistant/.test(c.out); },
    say: async (text) => { c.send(`/prompt ${text}`); },
    rows,
    heard: async (text, answer) => {
      const at = c.out.indexOf(`" asks: ${text}`);
      return at >= 0 && c.out.indexOf(answer, at) >= 0;
    },
    nudge: async () => { c.send('/pair status'); },
  };
};

const CHAT = { browser: browserChat, desktop: desktopChat, cli: cliChat };
export const chatOf = (peer) => CHAT[peer.kind](peer);
