// What a STUN or TURN address is (contracts/pair §8, common/fixtures/pair/addresses.json `stun`,
// `turn`): the scheme, a host (a name or a bracketed IPv6 address) and an optional port 1–65535.
// TURN is a UDP relay, its login in fields of its own. Desktop twin: PairConfig.hpp; cli: pair/config.zig.
const shape = (scheme) => new RegExp(`^${scheme}:(?:[A-Za-z0-9.-]+|\\[[0-9A-Fa-f:.]+\\])(?::(\\d{1,5}))?$`);
const STUN = shape('stun');
const TURN = shape('turn');

const matches = (re, text) => {
  const m = re.exec(typeof text === 'string' ? text : '');
  return !!m && (m[1] === undefined || (Number(m[1]) >= 1 && Number(m[1]) <= 65535));
};

export const isStunAddress = (text) => matches(STUN, text);
export const isTurnAddress = (text) => matches(TURN, text);
