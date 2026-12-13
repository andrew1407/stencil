// The functions the bot capture runs INSIDE Telegram Web's page (bot/chat.mjs): each is passed to
// page.evaluate or waitForFunction, so it uses nothing from this module's scope.

// Runs in the page (the client's CSP forbids eval): the newest incoming message id. Ids grow,
// so "newer than" survives the list unloading old messages.
export const newestIncoming = (sel) => Math.max(0, ...[...document.querySelectorAll(sel)]
  .filter((el) => !el.classList.contains('own'))
  .map((el) => Number(el.getAttribute('data-message-id')) || 0));

// `expect` incoming messages newer than `since` have landed below the newest own message, and no
// `notice` (a progress line the bot deletes when it is done) is still showing.
export const answered = ([sel, since, expect, notice]) => {
  const all = [...document.querySelectorAll(sel)];
  const below = all.slice(all.findLastIndex((el) => el.classList.contains('own')) + 1);
  const fresh = below.filter((el) => Number(el.getAttribute('data-message-id')) > since);
  // The progress line is not part of the answer: a deleted one can linger in Telegram Web's list,
  // so the answer is the fresh messages other than it.
  const replies = notice ? fresh.filter((el) => !new RegExp(notice).test(el.innerText)) : fresh;
  return replies.length >= expect;
};

// Every picture in the `n` newest messages has loaded: a photo grows from its placeholder.
export const pictured = ([sel, n]) => [...document.querySelectorAll(sel)].slice(-n)
  .every((el) => [...el.querySelectorAll('img:not(.emoji)')].every((img) => img.complete));

// The height the `n` newest messages span, from the top of the oldest to the bottom of the newest.
export const spanOf = (els, n) => {
  const kept = els.slice(-n);
  return kept.length ? Math.round(kept[kept.length - 1].getBoundingClientRect().bottom - kept[0].getBoundingClientRect().top) : 0;
};

// Playwright's Chromium draws a colour emoji wider than its advance, over the space after it
// ("🎨Filter" where Telegram shows "🎨 Filter"): a button whose label opens with one is marked, and
// STILL_CSS gives that first letter (the emoji) a margin. An attribute, since React rewrites text.
export const markEmojiLabels = () => {
  for (const span of document.querySelectorAll('.Message .message-content-wrapper button.Button > span')) {
    if (/^\p{Extended_Pictographic}/u.test(span.textContent)) span.parentElement.dataset.emojiFirst = '';
  }
  // A progress line the bot already deleted can linger in the list: it is kept out of the shot.
  for (const el of document.querySelectorAll('.MessageList .Message:not(.own)')) {
    if (/^(Running your script|Working on your request)/.test(el.innerText.trim())) el.dataset.progress = '';
  }
};

// The `n` newest messages as one line each (id, own, text), for a wait that gave up.
export const lastMessages = ([sel, n]) => [...document.querySelectorAll(sel)].slice(-n).map((el) =>
  `${el.getAttribute('data-message-id')}${el.classList.contains('own') ? ' own' : ''} ${el.innerText.replace(/\s+/g, ' ').slice(0, 50)}`);
