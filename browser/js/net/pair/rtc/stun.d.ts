// What a STUN or TURN address is (contracts/pair §8).
/** `stun:<host>[:<port>]`, nothing else; `addresses.json` `stun` is its corpus. */
export declare const isStunAddress: (text: unknown) => boolean;
/** `turn:<host>[:<port>]` (a UDP relay, no login in it); `addresses.json` `turn` is its corpus. */
export declare const isTurnAddress: (text: unknown) => boolean;
