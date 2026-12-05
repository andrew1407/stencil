// The side panel's rescan triggers: a tab switch, or the active tab finishing a load, in the
// window the panel belongs to. Tab events from every other window leave its list alone.
export const watchOwnWindowTabs = (rescan, ownWindowId = chrome.windows.getCurrent().then((w) => w.id)) => {
  const own = Promise.resolve(ownWindowId).catch(() => null);
  const inOwn = async (windowId) => { const id = await own; return id == null || windowId === id; };
  chrome.tabs.onActivated.addListener(async ({ windowId }) => { if (await inOwn(windowId)) rescan(); });
  chrome.tabs.onUpdated.addListener(async (_id, info, tab) => {
    if (tab.active && info.status === 'complete' && await inOwn(tab.windowId)) rescan();
  });
};
