// A toolbar select's list left open when a hotkey opens a window over it closes, as a press outside would
// (browser/js/ui/control/customSelect.js, modal/drag.js showBox): it never floats over the window.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../../helpers/boot.js';

test('an open select list closes when a hotkey opens a window over it', async ({ page }) => {
  await gotoApp(page, { motion: 'none' });
  const trigger = page.locator('#page-fit').locator('xpath=..').locator('[aria-expanded]').first();
  await trigger.click();
  await expect(trigger).toHaveAttribute('aria-expanded', 'true');
  await page.keyboard.press('Control+Shift+P');   // Open Projects (hotkeysConfig.json openProjects)
  await expect(page.locator('#projects-modal-overlay')).toHaveClass(/modal-open/);
  await expect(trigger, 'the list under the window closed').toHaveAttribute('aria-expanded', 'false');
});
