// A Markdown note with a ```stencil fence: the editor colours the fence as .stc, and the built-in
// Markdown preview beside it colours it the same way (vscode-extension/syntaxes/stcMarkdown).
import { settle, waitForStable } from '../lib/waits.mjs';
import { TIMEOUTS, resizeWindow, still } from './view.mjs';

// Wide enough that the note and its preview each keep the fence's longest line on one row.
const WIDE = Object.freeze({ width: 1800, height: 900 });

export const MARKDOWN_STEPS = Object.freeze([
  { name: 'markdown-fence', run: async (ctx) => {
    await resizeWindow(ctx, WIDE);
    await ctx.host.openFile('cat-notes.md');
    await ctx.host.runCommand('Markdown: Open Preview to the Side');
    // A webview sits in the workbench's overlay layer, not inside the editor part.
    await ctx.page.locator('iframe.webview').first().waitFor({ timeout: TIMEOUTS.widgetMs })
      .catch(async (err) => { await ctx.page.screenshot({ path: '.out/markdown-fence-failed.png' }); throw err; });
    await waitForStable(ctx.page, () => document.querySelectorAll('.part.editor .editor-group-container').length,
      { idleMs: 800, timeoutMs: TIMEOUTS.widgetMs });
    await settle(1500);   // the preview's webview paints after the group opens
    // Both groups' title rows give the width, the note's rendered lines the height.
    await still(ctx, 'markdown-fence', '.part.editor .editor-group-container > .title', '.view-line');
    await ctx.host.runCommand('View: Close All Editors');
    await ctx.host.openFile('example.stc');
    await resizeWindow(ctx);
  } },
]);
