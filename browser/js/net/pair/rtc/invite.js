// A WebRTC pairing's hand-over in codes: the host's invite (offer + secret) and the guest's answer,
// each side's verification code, and the open link (contracts/pair/pair-contract.md §8).
// Desktop twin: desktop/src/net/pair/rtc/RtcInvite.cpp.
import { startOffer, answerOffer } from './link.js';
import { encodeCode, decodeCode, newSecret } from './codes.js';
import { verificationOfSdp } from './verify.js';
import { readTurnLogin } from './turnLogin.js';

// The host's side: `code` to hand over, then `accept(answerCode)` → { link, peerName, verification }.
// `turn` defaults to this session's held relay login (rtc/turnLogin.js); the code never carries it.
export const createInvite = async ({ name = '', stun = '', turn = readTurnLogin(), RTCPeerConnectionImpl } = {}) => {
  const secret = newSecret();
  const offer = await startOffer({ stun, turn, RTCPeerConnectionImpl });
  const code = await encodeCode('offer', { sdp: offer.sdp, secret, name }).catch((err) => { offer.cancel(); throw err; });
  let used = false;
  return {
    code,
    secret,
    // Once an answer has decoded the invite is used up, whether or not its connection opened.
    get spent() { return used; },
    async accept(answerCode) {
      if (used) throw new Error('this invite was already answered — make a new one');
      const answer = await decodeCode('answer', answerCode);
      used = true;
      const verification = await verificationOfSdp(offer.sdp, answer.sdp);
      const link = await offer.accept(answer.sdp);
      return { link, peerName: answer.name, verification };
    },
    cancel: offer.cancel,
  };
};

// The guest's side of an invite code: the answer `code` to send back, the host's name, the
// verification code, and `link`, which resolves once the host applies the answer.
export const answerInvite = async (offerCode, { name = '', stun = '', turn = readTurnLogin(), RTCPeerConnectionImpl } = {}) => {
  const offer = await decodeCode('offer', offerCode);
  const answer = await answerOffer(offer.sdp, { stun, turn, RTCPeerConnectionImpl });
  const made = Promise.all([encodeCode('answer', { sdp: answer.sdp, name }), verificationOfSdp(answer.sdp, offer.sdp)]);
  const [code, verification] = await made.catch((err) => { answer.cancel(); throw err; });
  return {
    code,
    secret: offer.secret,
    hostName: offer.name,
    verification,
    link: answer.link,
    cancel: answer.cancel,
  };
};
