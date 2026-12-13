// The pairing's numbers read from common/config/pair.json, and the words and addresses judged by
// its patterns (contracts/pair/pair-contract.md §4, §7, §8). Browser twin: the PAIR imports of
// browser/js/net/pair/, deviceName.js cleanName, core/connection/urlRules.js isPairAddress and rtc/stun.js.
#include "PairConfig.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrl>

namespace stencil::net::pair {

  namespace {
    void loadCaps(const QJsonObject& o, Caps& c) {
      const auto n = [&o](const char* key) { return qint64(o.value(QLatin1String(key)).toDouble()); };
      c.maxFrameBytes = n("maxFrameBytes");
      c.maxJsonBytes = n("maxJsonBytes");
      c.maxJsonDepth = int(n("maxJsonDepth"));
      c.maxJsonValues = n("maxJsonValues");
      c.maxHeadBytes = n("maxHeadBytes");
      c.maxBodyBytes = n("maxBodyBytes");
      c.maxStreams = int(n("maxStreams"));
      c.maxGuests = int(n("maxGuests"));
      c.maxNameChars = int(n("maxNameChars"));
      c.maxGuestProjects = int(n("maxGuestProjects"));
      c.maxGuestBytes = n("maxGuestBytes");
      c.maxIdChars = int(n("maxIdChars"));
      c.maxProjectNameChars = int(n("maxProjectNameChars"));
      c.maxRecordSide = int(n("maxRecordSide"));
      c.maxChatEntries = int(n("maxChatEntries"));
      c.maxChatChars = int(n("maxChatChars"));
      c.maxRecordBytes = n("maxRecordBytes");
      c.maxChatPending = int(n("maxChatPending"));
      c.maxChatPendingPerGuest = int(n("maxChatPendingPerGuest"));
      c.maxChatImages = int(n("maxChatImages"));
      c.maxChatImageBytes = n("maxChatImageBytes");
      c.maxChatImageSide = int(n("maxChatImageSide"));
      c.maxChatImagePixels = n("maxChatImagePixels");
      c.maxChatImageStore = n("maxChatImageStore");
    }

    QStringList words(const QJsonValue& v) {
      QStringList out;
      for (const QJsonValue& w : v.toArray()) out << w.toString();
      return out;
    }

    Config loadConfig() {
      Config c;
      QFile f(QStringLiteral(":/config/pair.json"));
      if (!f.open(QIODevice::ReadOnly)) return c;
      const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
      const auto group = [&o](const char* g) { return o.value(QLatin1String(g)).toObject(); };
      const auto num = [&group](const char* g, const char* key) { return qint64(group(g).value(QLatin1String(key)).toDouble()); };
      c.protocolVersion = o.value(QLatin1String("protocolVersion")).toInt();
      const QJsonObject frame = group("frame");
      const QJsonObject types = frame.value(QLatin1String("types")).toObject();
      for (auto it = types.begin(); it != types.end(); ++it) c.types.insert(it.key(), it.value().toInt());
      c.finFlag = frame.value(QLatin1String("flags")).toObject().value(QLatin1String("fin")).toInt();
      loadCaps(group("caps"), c.caps);
      c.timing = {int(num("timing", "pingIntervalMs")), int(num("timing", "idleTimeoutMs")),
                  int(num("timing", "helloTimeoutMs")), int(num("timing", "requestTimeoutMs")),
                  int(num("timing", "gatherTimeoutMs")), int(num("timing", "inviteTtlMs"))};
      c.chunkLoopback = int(num("chunk", "loopback"));
      c.chunkRtc = int(num("chunk", "rtc"));
      c.bufferedHighBytes = num("rtc", "bufferedHighBytes");
      c.bufferedLowBytes = num("rtc", "bufferedLowBytes");
      c.channelLabel = group("rtc").value(QLatin1String("channelLabel")).toString();
      c.addressSuffix = group("address").value(QLatin1String("suffix")).toString();
      c.linkIdPattern = group("address").value(QLatin1String("linkIdPattern")).toString();
      c.tokenPrefix = group("token").value(QLatin1String("prefix")).toString();
      c.tokenRandomBytes = int(num("token", "randomBytes"));
      c.tokenMaxPerLink = int(num("token", "maxPerLink"));
      const QJsonObject chat = group("chat");
      c.chatGuestOps = words(chat.value(QLatin1String("guestOps")));
      c.chatImageTypes = words(chat.value(QLatin1String("imageTypes")));
      c.chatImageIdPattern = chat.value(QLatin1String("imageIdPattern")).toString();
      c.chatMaxEntryId = num("chat", "maxEntryId");
      c.accessLevels = words(group("access").value(QLatin1String("levels")));
      c.accessDefault = group("access").value(QLatin1String("default")).toString();
      c.code = group("code");
      c.verifyDigits = int(num("verify", "digits"));
      c.closeCodes = words(o.value(QLatin1String("closeCodes")));
      c.turnSessionTtlMinutes = int(num("turn", "sessionTtlMinutes"));
      c.loaded = c.protocolVersion > 0 && !c.addressSuffix.isEmpty() && frame.value(QLatin1String("headerBytes")).toInt() == HEADER_BYTES;
      return c;
    }

    // §4's control characters: C0, DEL, C1, U+061C, U+200E/F, U+202A–U+202E and U+2066–U+2069.
    bool isControl(char16_t u) {
      return u < 0x20 || (u >= 0x7f && u <= 0x9f) || u == 0x061c || u == 0x200e || u == 0x200f ||
             (u >= 0x202a && u <= 0x202e) || (u >= 0x2066 && u <= 0x2069);
    }
  }  // namespace

  const Config& config() {
    static const Config c = loadConfig();
    return c;
  }

  QString randomWord(int n) {
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    QString out;
    for (int i = 0; i < n; ++i) out += QLatin1Char(chars[QRandomGenerator::system()->bounded(36)]);
    return out;
  }

  QByteArray randomBytes(int n) {
    QByteArray b(qMax(0, n), '\0');
    for (char& c : b) c = char(QRandomGenerator::system()->bounded(256));
    return b;
  }

  QString trimAscii(const QString& s) {
    static const QRegularExpression edge(QStringLiteral("\\A[ \\t\\r\\n]+|[ \\t\\r\\n]+\\z"));
    return QString(s).remove(edge);
  }

  QString cleanPeerText(const QString& text, int max) {
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
      const QChar c = text.at(i);
      if (c.isHighSurrogate() && i + 1 < text.size() && text.at(i + 1).isLowSurrogate()) {
        out += c;
        out += text.at(++i);
      } else if (c.isSurrogate()) {
        out += QChar(QChar::ReplacementCharacter);
      } else if (!isControl(c.unicode())) {
        out += c;
      }
    }
    return cutChars(out, max);
  }

  bool isIceAddress(const QString& scheme, const QString& text) {
    const QRegularExpression re(QRegularExpression::anchoredPattern(
        scheme + QStringLiteral(":(?:[A-Za-z0-9.-]+|\\[[0-9A-Fa-f:.]+\\])(?::(\\d{1,5}))?")));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch()) return false;
    const QString port = m.captured(1);
    return port.isEmpty() || (port.toInt() >= 1 && port.toInt() <= 65535);
  }

  bool isLinkId(const QString& id) {
    // Anchored whole: PCRE's own `$` would also match before a trailing newline.
    static const QRegularExpression re(QRegularExpression::anchoredPattern(config().linkIdPattern));
    return !config().linkIdPattern.isEmpty() && re.match(id).hasMatch();
  }

  QString pairAddress(const QString& linkId) {
    return isLinkId(linkId) ? QStringLiteral("https://") + linkId + config().addressSuffix : QString();
  }

  bool isPairHost(const QString& host) {
    const QString& suffix = config().addressSuffix;
    return !suffix.isEmpty() && host.endsWith(suffix) && isLinkId(host.left(host.size() - suffix.size()));
  }

  bool isPairAddress(const QString& url) {
    const QUrl u(url);
    return u.isValid() && u.scheme() == QLatin1String("https") && isPairHost(u.host());
  }

}  // namespace stencil::net::pair
