// The Pairing window's Join tab: the host's invite code in, the answer code out.
import { notify } from '../../utils.js';
import { copyCode, pasteText } from './copyText.js';
import { busyWhile, enterPresses } from './busy.js';
import { showRow } from './motion.js';

export const wireJoinTab = (ctl, byId) => {
  const wrap = byId('pair-answer-wrap');
  const joinBtn = byId('pair-join');
  let answering = false;   // an answer is out, waiting for the host to let this side in
  const showAnswer = (on, animate = true) => { answering = on; showRow(wrap, on, animate); };
  joinBtn.addEventListener('click', () => busyWhile(joinBtn, async () => {
    const field = byId('pair-offer-in');
    try {
      const r = await ctl.join(field.value);
      byId('pair-answer-out').value = r.code;
      showAnswer(true);
      // A page without the clipboard (http on a network address) leaves the code for a copy by hand.
      if (await copyCode(r.code, byId('pair-answer-out'))) notify(`Answer copied — send it back to ${r.hostName || 'the host'}`, 'ok');
      else notify(`Copy the answer code and send it back to ${r.hostName || 'the host'}`, 'info');
      // The joined toast and a failed join's are the pairing's own (peers.js wireNotices).
      r.joined.then(() => { showAnswer(false); field.value = ''; }, () => {});
    } catch (err) { notify(`That invite didn't work — ${err.message}`, 'fail'); }
  }).then(() => { joinBtn.disabled = ctl.active; }));
  enterPresses(byId('pair-offer-in'), () => joinBtn);
  byId('pair-offer-paste').addEventListener('click', async () => {
    const why = await pasteText(byId('pair-offer-in'));
    if (why) notify(why, 'fail');
  });
  byId('pair-join-cancel').addEventListener('click', () => {
    ctl.leave();
    showAnswer(false);
    byId('pair-answer-out').value = '';
  });
  byId('pair-answer-copy').addEventListener('click', () => copyCode(byId('pair-answer-out').value, byId('pair-answer-out')));
  return {
    // A closed window keeps nothing (user report): the codes go, and an answer still waiting on its host is withdrawn.
    reset: () => {
      if (answering && ctl.state.status !== 'joined') ctl.leave();
      showAnswer(false, false);
      byId('pair-offer-in').value = '';
      byId('pair-answer-out').value = '';
    },
    render: (s, animate = false) => {
      if (s.status !== 'joining' && s.status !== 'idle' && answering) showAnswer(false, animate);
      byId('pair-join').disabled = ctl.active;   // one pairing at a time: leave before joining another
      byId('pair-offer-paste').disabled = ctl.active;
    },
  };
};
