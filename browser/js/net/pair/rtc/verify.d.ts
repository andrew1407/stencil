// The verification code both sides of a WebRTC pairing show (contracts/pair §8).

/** True for an SDP whose `a=fingerprint` lines differ, or one of which is malformed: its code decodes to nothing (§8). */
export declare const fingerprintsRefused: (sdp: string) => boolean;
/** `<alg> <HEX:WITH:COLONS>`, or null when the SDP names no fingerprint, two that differ or a malformed one. */
export declare const sdpFingerprint: (sdp: string) => string | null;
export declare const verificationCode: (a: string, b: string) => Promise<string>;
/** '' when either SDP lacks a fingerprint. */
export declare const verificationOfSdp: (localSdp: string, remoteSdp: string) => Promise<string>;
