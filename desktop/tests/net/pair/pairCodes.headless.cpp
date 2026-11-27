// common/fixtures/pair/codes.json through the real PairCodes: the decode and round-trip vectors,
// every malformed code's reason, the fingerprint lines and the verification codes — and the
// capped inflater against qCompress at every level, under its cap and cut short.
#include "CappedInflate.hpp"
#include "PairCodes.hpp"
#include "pairCorpusParts.hpp"

#include <QRandomGenerator>

using namespace stencil::net::pair;

namespace paircorpus {

  namespace {
    CodeKind kindOf(const QJsonObject& e) {
      return e.value("kind").toString() == QLatin1String("offer") ? CodeKind::OFFER : CodeKind::ANSWER;
    }
    QString prefix(CodeKind k) {
      return config().code.value(k == CodeKind::OFFER ? "offerPrefix" : "answerPrefix").toString();
    }

    QByteArray zlibOf(const QByteArray& data, int level) { return qCompress(data, level).mid(4); }

    void checkInflate() {
      QRandomGenerator rng(7);
      QByteArray noise(70000, '\0');
      for (char& b : noise) b = char(rng.bounded(256));
      const QByteArray sdp = QByteArray("v=0\r\na=fingerprint:sha-256 AB:CD\r\na=candidate:1 1 udp 1 ").repeated(400);
      const QList<QByteArray> samples{"x", noise.left(100), noise.left(5000), noise, sdp};
      int ok = 0, all = 0;
      for (const QByteArray& data : samples)
        for (const int level : {0, 1, 6, 9}) {
          QByteArray out;
          ++all;
          ok += inflateCapped(zlibOf(data, level), 1 << 20, out) == InflateResult::OK && out == data;
        }
      check(ok == all, qPrintable(QStringLiteral("qCompress output inflates back whole (%1/%2)").arg(ok).arg(all)));
      QByteArray out("stale");
      // qCompress writes no stream for empty input; this is zlib's own.
      check(inflateCapped(QByteArray::fromHex("789c030000000001"), 16, out) == InflateResult::OK && out.isEmpty(),
            "the empty stream inflates to nothing");
      const QByteArray exact = zlibOf(noise.left(65536), 6);
      check(inflateCapped(exact, 65536, out) == InflateResult::OK, "a stream of exactly the cap inflates");
      check(inflateCapped(exact, 65535, out) == InflateResult::TOO_LARGE && out.isEmpty(), "one byte over the cap stops");
      const QByteArray bomb = zlibOf(QByteArray(8 << 20, ' '), 9);
      check(inflateCapped(bomb, 65536, out) == InflateResult::TOO_LARGE && out.isEmpty(),
            "an 8 MiB bomb stops at the cap");
      const QByteArray small = zlibOf(sdp.left(3000), 6);
      int cut = 0;
      for (qsizetype n = 0; n < small.size(); ++n) cut += inflateCapped(small.left(n), 65536, out) != InflateResult::OK;
      check(cut == small.size(), "every stream cut short is refused");
      check(inflateCapped(small + 'x', 65536, out) == InflateResult::BAD, "bytes after the checksum are refused");
      for (qsizetype i = 0; i < small.size(); ++i) {
        QByteArray flipped = small;
        flipped[i] = char(flipped[i] ^ 0x5a);
        inflateCapped(flipped, 4096, out);
        if (out.size() > 4096) check(false, "a garbled stream stays under its cap");
      }
    }
  }  // namespace

  void walkCodes() {
    const QJsonObject c = corpus("pair/codes.json");
    for (const QJsonValue& v : c.value("decode").toArray()) {
      const QJsonObject e = v.toObject();
      QJsonObject got;
      QString reason;
      const bool ok = decodeCode(kindOf(e), e.value("code").toString(), got, reason);
      check(ok, qPrintable("decode " + e.value("name").toString() + " " + reason));
      checkJsonEq(got, e.value("payload"), "decode " + e.value("name").toString() + " gives its payload");
    }
    int n = 0;
    for (const QJsonValue& v : c.value("roundTrip").toArray()) {
      const QJsonObject e = v.toObject();
      const QString code = encodeCode(kindOf(e), e.value("payload").toObject());
      QJsonObject got;
      QString reason;
      check(code.startsWith(prefix(kindOf(e))) && decodeCode(kindOf(e), code, got, reason),
            qPrintable(QStringLiteral("round trip %1 encodes and decodes").arg(++n)));
      checkJsonEq(got, e.value("payload"), QStringLiteral("round trip %1 gives its payload back").arg(n));
    }
    for (const QJsonValue& v : c.value("malformed").toArray()) {
      const QJsonObject e = v.toObject();
      const QString code = e.contains("fill") ? prefix(kindOf(e)) + QString(e.value("fill").toInt(), 'A')
                                              : e.value("code").toString();
      QJsonObject got;
      QString reason;
      const bool ok = decodeCode(kindOf(e), code, got, reason);
      const QString want = e.value("error").toString();
      check(!ok && reason == want, qPrintable(QStringLiteral("malformed %1 is %2 (got '%3')")
                                                  .arg(e.value("name").toString(), want, reason)));
    }
    for (const QJsonValue& v : c.value("fingerprints").toArray()) {
      const QJsonObject e = v.toObject();
      check(sdpFingerprint(e.value("sdp").toString()) == e.value("fingerprint").toString(),
            qPrintable("fingerprint " + e.value("name").toString()));
    }
    n = 0;
    for (const QJsonValue& v : c.value("verify").toArray()) {
      const QJsonObject e = v.toObject();
      check(verificationCode(e.value("a").toString(), e.value("b").toString()) == e.value("code").toString(),
            qPrintable(QStringLiteral("verification code %1").arg(++n)));
    }
    const QString secret = newPairSecret();
    check(QByteArray::fromBase64(secret.toLatin1(), QByteArray::Base64UrlEncoding).size() ==
              config().code.value("secretBytes").toInt(),
          "a new secret is code.secretBytes random bytes, base64url");
    CodeKind k;
    check(codeKind("  " + prefix(CodeKind::ANSWER) + "x", k) && k == CodeKind::ANSWER && !codeKind("nope", k),
          "a pasted code names its kind by its prefix");
    checkInflate();
  }

}  // namespace paircorpus
