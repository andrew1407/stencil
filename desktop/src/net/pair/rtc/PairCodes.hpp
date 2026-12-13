#pragma once
// The copy/paste signaling codes — a prefix, then base64url of a u32 big-endian JSON length and the
// zlib-deflated JSON, qCompress's own layout — and the eight-digit verification code over two DTLS
// fingerprints (contracts/pair/pair-contract.md §8). Browser twins: browser/js/net/pair/rtc/codes.js
// and rtc/verify.js; corpus common/fixtures/pair/codes.json.
#include <QJsonObject>
#include <QString>

namespace stencil::net::pair {

  enum class CodeKind { OFFER, ANSWER };

  // A random `code.secretBytes`-byte secret, base64url without padding.
  QString newPairSecret();
  // Empty when `payload` is not a valid one of its kind; `reason` then says why.
  QString encodeCode(CodeKind kind, const QJsonObject& payload, QString* reason = nullptr);
  // The payload with only the kind's fields (`sdp`, `secret` for an offer, `name`), or false with
  // `reason`: tooLong, prefix, base64, truncated, tooLarge, inflate, length, json, sdp or secret.
  bool decodeCode(CodeKind kind, const QString& text, QJsonObject& payload, QString& reason);
  // Which kind a pasted code is; false for neither.
  bool codeKind(const QString& text, CodeKind& kind);

  // `<alg lower-case> <HEX UPPER-CASE WITH COLONS>` of an SDP's a=fingerprint line, or empty.
  QString sdpFingerprint(const QString& sdp);
  QString verificationCode(const QString& a, const QString& b);
  // Empty when either SDP lacks a fingerprint.
  QString verificationOfSdp(const QString& localSdp, const QString& remoteSdp);

}  // namespace stencil::net::pair
