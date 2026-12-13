// What a bot capture leaves behind, taken away once it ends: the bot's memory of this account
// (its picture, pen, page fit, chat mode, connections) and the chat's history in Telegram.
// Best effort: a step that fails is reported and the rest still run; the shots are kept either way.
const STATE_RESET = Object.freeze(['/drop', '/chat off', '/disconnect']);
// Telegram Web A's chat menu and its confirm dialog, matched by their English labels. A bot's
// chat offers Delete Chat, not Clear History; the next run then presses START (bot/chat.mjs).
const MENU_BUTTON = '.MiddleHeader button[aria-label="More options"], .MiddleHeader button[aria-label="More actions"]';
const CLEAR_ITEM = /^(Clear History|Delete Chat|Delete and Stop)/i;
const CONFIRM = /^(Clear History|Delete Chat|Delete( for me)?|Delete and Stop)$/i;

const step = async (what, run) => {
  try { await run(); return true; } catch (err) { console.warn(`  cleanup: ${what} failed (${err.message.split('\n')[0]})`); return false; }
};

// `ownBot`: the bot was started for this run with throwaway data (bot/process.mjs), so its state
// needs no commands; a live bot is told to forget instead. `keepChat` leaves the history.
export async function cleanUp(page, chat, { ownBot, keepChat, waits }) {
  if (!ownBot) {
    for (const command of STATE_RESET) await step(command, () => chat.send(command));
  }
  if (keepChat) return;
  const cleared = await step('clearing the chat history', async () => {
    await page.locator(MENU_BUTTON).first().click({ timeout: waits.menuMs });
    await page.locator('.MenuItem:visible').filter({ hasText: CLEAR_ITEM }).first().click({ timeout: waits.menuMs });
    await page.locator('.Modal button:visible').filter({ hasText: CONFIRM }).last().click({ timeout: waits.menuMs });
    await page.locator('.Modal').first().waitFor({ state: 'hidden', timeout: waits.menuMs });
  });
  if (cleared) console.log('cleanup: chat history cleared');
}
