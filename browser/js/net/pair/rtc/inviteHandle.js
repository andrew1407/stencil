// What the controller hands out for one invite code: the access its guest gets (§6b), choosable until
// that guest is welcomed, the accept that lets it in, and the cancel. Desktop twin: PairController::invite.
import { isAccess, newGuestAccess } from '../../../core/settings/pairAccess.js';

// `admit(link, verification, access)` adds the answered link; `access` is read as its guest is welcomed.
export const inviteHandle = (inv, { expired, withdraw, admit, changed }) => {
  let access = newGuestAccess();
  let closed = false;   // cancelled, or given up by the failed answer that spent it: done once
  const close = () => {
    if (closed) return;
    closed = true;
    withdraw();
    inv.cancel();
    changed();
  };
  return {
    code: inv.code,
    get spent() { return inv.spent; },
    get expired() { return expired(); },
    get access() { return access; },
    set access(a) { if (isAccess(a) && a !== access) { access = a; changed(); } },
    // Only the answer that spends the invite may give it up: a later one never closes its guest's link.
    accept: async (answerCode, { tabId = '' } = {}) => {
      const fresh = !inv.spent;
      try {
        const { link, peerName, verification } = await inv.accept(answerCode);
        withdraw();
        link.verification = verification;   // the code belongs to this guest (contract §8)
        link.tabId = tabId;                 // '' unless another tab of this browser
        admit(link, verification, () => access);
        return { peerName, verification };
      } catch (err) {
        if (fresh && inv.spent) close();
        throw err;
      }
    },
    cancel: close,
  };
};
