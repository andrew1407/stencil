#include "PairCodes.hpp"
#include "CappedInflate.hpp"
#include "PairConfig.hpp"
#include "PairFrames.hpp"

#include <QCryptographicHash>
#include <QHostAddress>
#include <QRegularExpression>
#include <QtEndian>
#include <algorithm>

namespace stencil::net::pair {

  namespace {
    QString prefixOf(CodeKind kind) {
      return config().code.value(kind == CodeKind::OFFER ? "offerPrefix" : "answerPrefix").toString();
    }
    qint64 codeNumber(const char* key) { return static_cast<qint64>(config().code.value(key).toDouble()); }

    QString toBase64Url(const QByteArray& bytes) {
      return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    }

    // Null for text outside the url alphabet or of a length no encoding has.
    bool fromBase64Url(const QString& text, QByteArray& out) {
      static const QRegularExpression alphabet(QStringLiteral("^[A-Za-z0-9_-]*$"));
      if (!alphabet.match(text).hasMatch() || text.size() % 4 == 1) return false;
      const auto r = QByteArray::fromBase64Encoding(text.toLatin1(), QByteArray::Base64UrlEncoding |
                                                                         QByteArray::AbortOnBase64DecodingErrors);
      out = r.decoded;
      return bool(r);
    }

    // String(v ?? '') as the browser reads a name.
    QString textOf(const QJsonValue& v) {
      if (v.isString()) return v.toString();
      if (v.isDouble()) return QString::number(v.toDouble());
      if (v.isBool()) return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
      return QString();
    }

    QString withoutCr(const QString& line) { return line.endsWith('\r') ? line.chopped(1) : line; }

    // Each distinct `a=fingerprint` line, normalized; `ok` false for one past reading. DTLS may check any of
    // them, so two that differ or a malformed one refuse the SDP (§8).
    QStringList fingerprintsOf(const QString& sdp, bool& ok) {
      static const QRegularExpression line(QRegularExpression::anchoredPattern(QStringLiteral("a=fingerprint:(\\S+) ([0-9a-fA-F:]+)\\s*")));
      QStringList all;
      ok = true;
      for (const QString& raw : sdp.split('\n')) {
        if (!raw.startsWith(QLatin1String("a=fingerprint:"))) continue;
        const QRegularExpressionMatch m = line.match(withoutCr(raw));
        if (!m.hasMatch()) return ok = false, QStringList();
        const QString fp = m.captured(1).toLower() + ' ' + m.captured(2).toUpper();
        if (!all.contains(fp)) all << fp;
      }
      return all;
    }

    // §8: a candidate's connection address is an IPv4 or IPv6 literal or an mDNS name, never a name to resolve.
    bool candidateOk(const QString& line) {
      static const QRegularExpression ipv4(QRegularExpression::anchoredPattern(
          QStringLiteral("(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)(\\.(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)){3}")));
      static const QRegularExpression mdns(QRegularExpression::anchoredPattern(QStringLiteral("[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)*\\.local")),
                                           QRegularExpression::CaseInsensitiveOption);
      static const QRegularExpression v6chars(QRegularExpression::anchoredPattern(QStringLiteral("[0-9A-Fa-f:.]+")));
      const QString address = line.mid(int(qstrlen("a=candidate:"))).split(' ').value(4);
      if (ipv4.match(address).hasMatch() || mdns.match(address).hasMatch()) return true;
      QHostAddress a;
      return v6chars.match(address).hasMatch() && address.contains(':') && a.setAddress(address) &&
             a.protocol() == QAbstractSocket::IPv6Protocol;
    }

    QString withoutNamedCandidates(const QString& sdp) {
      QStringList kept;
      for (const QString& line : sdp.split('\n'))
        if (!line.startsWith(QLatin1String("a=candidate:")) || candidateOk(withoutCr(line))) kept << line;
      return kept.join('\n');
    }

    bool normalize(CodeKind kind, const QJsonObject& v, QJsonObject& out, QString& reason) {
      const QJsonValue sdp = v.value("sdp");
      bool readable = false;
      if (!sdp.isString() || !sdp.toString().startsWith(QLatin1String("v=0")) ||
          fingerprintsOf(sdp.toString(), readable).size() > 1 || !readable) {
        reason = QStringLiteral("sdp");
        return false;
      }
      out = QJsonObject{{"sdp", withoutNamedCandidates(sdp.toString())}};
      if (kind == CodeKind::OFFER) {
        QByteArray raw;
        const QJsonValue secret = v.value("secret");
        if (!secret.isString() || !fromBase64Url(secret.toString(), raw) || raw.size() != codeNumber("secretBytes")) {
          reason = QStringLiteral("secret");
          return false;
        }
        out.insert("secret", secret);
      }
      out.insert("name", cleanPeerName(textOf(v.value("name"))));
      return true;
    }

    // The text less its ASCII white space (§8).
    QString squeezed(const QString& text) {
      static const QRegularExpression space(QStringLiteral("[ \\t\\r\\n]+"));
      return QString(text).remove(space);
    }

    bool failed(QString& reason, const char* why) {
      reason = QLatin1String(why);
      return false;
    }
  }  // namespace

  QString newPairSecret() { return toBase64Url(randomBytes(int(codeNumber("secretBytes")))); }

  QString encodeCode(CodeKind kind, const QJsonObject& payload, QString* reason) {
    QJsonObject clean;
    QString why;
    if (!normalize(kind, payload, clean, why)) {
      if (reason) *reason = why;
      return QString();
    }
    return prefixOf(kind) + toBase64Url(qCompress(jsonBytes(clean)));
  }

  bool decodeCode(CodeKind kind, const QString& text, QJsonObject& payload, QString& reason) {
    const QString s = squeezed(text);
    if (s.size() > codeNumber("maxCodeChars")) return failed(reason, "tooLong");
    const QString prefix = prefixOf(kind);
    if (!s.startsWith(prefix)) return failed(reason, "prefix");
    QByteArray raw;
    if (!fromBase64Url(s.mid(prefix.size()), raw)) return failed(reason, "base64");
    if (raw.size() < 5) return failed(reason, "truncated");
    const quint32 declared = qFromBigEndian<quint32>(raw.constData());
    const qint64 cap = codeNumber("maxJsonBytes");
    if (declared > cap) return failed(reason, "tooLarge");
    QByteArray json;
    const InflateResult inflated = inflateCapped(raw.mid(4), cap, json);
    if (inflated == InflateResult::TOO_LARGE) return failed(reason, "tooLarge");
    if (inflated != InflateResult::OK) return failed(reason, "inflate");
    if (json.size() != qsizetype(declared)) return failed(reason, "length");
    QJsonObject v;
    if (!parseObject(json, v, config().caps.maxJsonDepth)) return failed(reason, "json");
    return normalize(kind, v, payload, reason);
  }

  bool codeKind(const QString& text, CodeKind& kind) {
    const QString s = squeezed(text);
    if (s.startsWith(prefixOf(CodeKind::OFFER))) kind = CodeKind::OFFER;
    else if (s.startsWith(prefixOf(CodeKind::ANSWER))) kind = CodeKind::ANSWER;
    else return false;
    return true;
  }

  QString sdpFingerprint(const QString& sdp) {
    bool ok = false;
    const QStringList all = fingerprintsOf(sdp, ok);
    return ok && all.size() == 1 ? all.first() : QString();
  }

  QString verificationCode(const QString& a, const QString& b) {
    const QString text = std::min(a, b) + '\n' + std::max(a, b);
    const QByteArray d = QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256);
    const quint32 n = qFromBigEndian<quint32>(d.constData());
    const int digits = config().verifyDigits;
    quint32 mod = 1;
    for (int i = 0; i < digits; ++i) mod *= 10;
    return QString::number(n % mod).rightJustified(digits, '0');
  }

  QString verificationOfSdp(const QString& localSdp, const QString& remoteSdp) {
    const QString a = sdpFingerprint(localSdp);
    const QString b = sdpFingerprint(remoteSdp);
    return a.isEmpty() || b.isEmpty() ? QString() : verificationCode(a, b);
  }

}  // namespace stencil::net::pair
