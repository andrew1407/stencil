#include "PairChat.hpp"
#include "PairFrames.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

namespace stencil::net::pair {

  namespace {
    bool isRole(const QString& r) { return r == QLatin1String("user") || r == QLatin1String("assistant"); }

    // Whole quads of the base64 alphabet, at most two `=` closing the last: anything else does not decode strictly.
    bool strictBase64(const QByteArray& s) {
      if (s.size() % 4) return false;
      const qsizetype pad = s.endsWith("==") ? 2 : s.endsWith('=') ? 1 : 0;
      for (qsizetype i = 0; i < s.size() - pad; ++i) {
        const char c = s.at(i);
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '/')) return false;
      }
      return true;
    }

    // Absent, or an array of at most caps.maxChatImages `{id, type}` the contract names.
    bool imagesOf(const QJsonValue& v, QList<PairChatImageRef>& out) {
      if (v.isUndefined()) return true;
      if (!v.isArray() || v.toArray().size() > config().caps.maxChatImages) return false;
      for (const QJsonValue& item : v.toArray()) {
        const QString id = item.toObject().value(QLatin1String("id")).toString();
        const QString type = item.toObject().value(QLatin1String("type")).toString();
        if (!isChatImageId(id) || !isChatImageType(type)) return false;
        out.append({id, type});
      }
      return true;
    }
  }  // namespace

  bool isChatImageId(const QString& id) {
    static const QRegularExpression re(QRegularExpression::anchoredPattern(config().chatImageIdPattern));
    return !config().chatImageIdPattern.isEmpty() && re.match(id).hasMatch();
  }

  bool isChatImageType(const QString& type) { return config().chatImageTypes.contains(type); }

  bool chatImageSigned(const QString& type, const QByteArray& b) {
    if (type == QLatin1String("image/png")) return b.startsWith(QByteArray::fromHex("89504e470d0a1a0a"));
    if (type == QLatin1String("image/jpeg")) return b.startsWith(QByteArray::fromHex("ffd8ff"));
    if (type == QLatin1String("image/webp")) return b.size() >= 12 && b.startsWith("RIFF") && b.mid(8, 4) == "WEBP";
    return false;
  }

  namespace {
    quint32 u16be(const QByteArray& b, qsizetype i) { return quint32(uchar(b[i])) << 8 | uchar(b[i + 1]); }
    quint32 u16le(const QByteArray& b, qsizetype i) { return quint32(uchar(b[i + 1])) << 8 | uchar(b[i]); }
    quint32 u24le(const QByteArray& b, qsizetype i) { return quint32(uchar(b[i + 2])) << 16 | u16le(b, i); }
    quint32 u32le(const QByteArray& b, qsizetype i) { return u16le(b, i + 2) << 16 | u16le(b, i); }
    QSize sized(quint32 w, quint32 h) { return w > 0 && h > 0 && w <= 0x7fffffff && h <= 0x7fffffff ? QSize(int(w), int(h)) : QSize(); }

    // Segment by segment to the first frame header: SOF0–SOF15 but DHT, JPG and DAC (fixtures/imageHeader).
    QSize jpegSize(const QByteArray& b) {
      for (qsizetype at = 2; at + 9 <= b.size();) {
        const uchar marker = uchar(b[at + 1]);
        if (uchar(b[at]) != 0xff || marker == 0xff) { ++at; continue; }
        if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd9)) { at += 2; continue; }
        if (marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc)
          return sized(u16be(b, at + 7), u16be(b, at + 5));
        const quint32 length = u16be(b, at + 2);
        if (length < 2) return QSize();
        at += 2 + length;
      }
      return QSize();
    }

    QSize webpSize(const QByteArray& b) {
      if (b.size() < 30) return QSize();
      const QByteArray chunk = b.mid(12, 4);
      if (chunk == "VP8 ")
        return b.mid(23, 3) == "\x9d\x01\x2a" ? sized(u16le(b, 26) & 0x3fff, u16le(b, 28) & 0x3fff) : QSize();
      if (chunk == "VP8L")
        return uchar(b[20]) == 0x2f ? sized((u32le(b, 21) & 0x3fff) + 1, ((u32le(b, 21) >> 14) & 0x3fff) + 1) : QSize();
      return chunk == "VP8X" ? sized(u24le(b, 24) + 1, u24le(b, 27) + 1) : QSize();
    }
  }  // namespace

  QSize chatPictureSize(const QString& type, const QByteArray& b) {
    if (!chatImageSigned(type, b)) return QSize();
    if (type == QLatin1String("image/jpeg")) return jpegSize(b);
    if (type == QLatin1String("image/webp")) return webpSize(b);
    if (b.size() < 24 || b.mid(12, 4) != "IHDR") return QSize();
    return sized(u16be(b, 16) << 16 | u16be(b, 18), u16be(b, 20) << 16 | u16be(b, 22));
  }

  bool chatPictureOk(const QString& type, const QByteArray& bytes, const Caps& caps) {
    const QSize s = chatPictureSize(type, bytes);
    return s.isValid() && s.width() <= caps.maxChatImageSide && s.height() <= caps.maxChatImageSide &&
           qint64(s.width()) * s.height() <= caps.maxChatImagePixels;
  }

  QJsonObject chatEntryMessage(const PairChatEntry& e) {
    const bool user = e.role == QLatin1String("user");
    QJsonObject m{{"type", "chatEntry"}, {"id", e.id}, {"role", user ? "user" : "assistant"},
                  {"text", cutChars(e.text, config().caps.maxChatChars)}, {"by", user ? cleanPeerName(e.by) : QString()},
                  {"pending", e.pending}};
    QJsonArray images;
    for (const PairChatImageRef& r : e.images.mid(0, config().caps.maxChatImages))
      images.append(QJsonObject{{"id", r.id}, {"type", r.type}});
    if (!images.isEmpty()) m.insert("images", images);
    return m;
  }

  bool chatEventOf(const QJsonObject& e, std::optional<bool>& on, std::optional<bool>& ready, PairChatEntry& entry) {
    const QString type = e.value(QLatin1String("type")).toString();
    if (type == QLatin1String("chatStatus")) {
      if (!e.value(QLatin1String("ready")).isBool()) return false;
      ready = e.value(QLatin1String("ready")).toBool();
      return true;
    }
    if (type == QLatin1String("chat")) {
      if (!e.value(QLatin1String("on")).isBool()) return false;
      on = e.value(QLatin1String("on")).toBool();
      return true;
    }
    if (type != QLatin1String("chatEntry")) return false;
    const QJsonValue id = e.value(QLatin1String("id"));
    const double n = id.toDouble(-1);
    if (!id.isDouble() || n < 1 || n > double(config().chatMaxEntryId) || n != double(qint64(n))) return false;
    const QJsonValue role = e.value(QLatin1String("role")), text = e.value(QLatin1String("text")),
                     by = e.value(QLatin1String("by")), pending = e.value(QLatin1String("pending"));
    if (!role.isString() || !isRole(role.toString()) || !text.isString() || !by.isString() || !pending.isBool()) return false;
    QList<PairChatImageRef> images;
    if (!imagesOf(e.value(QLatin1String("images")), images)) return false;
    entry = {qint64(n), role.toString(), cutChars(text.toString(), config().caps.maxChatChars), cleanPeerName(by.toString()),
             pending.toBool(), images};
    return true;
  }

  QString chatPostOf(const QByteArray& body, const Caps& caps, QString& text, QList<PairChatImage>& images) {
    QJsonObject o;
    if (!parseObject(body, o, caps.maxJsonDepth)) return QStringLiteral("invalid JSON body");
    const QJsonValue words = o.value(QLatin1String("text")), list = o.value(QLatin1String("images"));
    text = trimAscii(words.toString());
    if (!words.isString() || charCount(text) > caps.maxChatChars)
      return QStringLiteral("text is a string of at most caps.maxChatChars characters");
    if (!list.isUndefined() && (!list.isArray() || list.toArray().size() > caps.maxChatImages))
      return QStringLiteral("images is an array of at most caps.maxChatImages pictures");
    for (const QJsonValue& v : list.toArray()) {
      const QString type = v.toObject().value(QLatin1String("type")).toString();
      const QJsonValue data = v.toObject().value(QLatin1String("data"));
      const QByteArray b64 = data.toString().toLatin1();
      if (!isChatImageType(type) || !data.isString() || !strictBase64(b64))
        return QStringLiteral("a picture is {type, data}: a type of chat.imageTypes and its bytes in base64");
      // A quad decodes to three bytes: a picture longer than the cap allows is refused before it is decoded.
      const QByteArray bytes = b64.size() / 4 * 3 > caps.maxChatImageBytes + 2 ? QByteArray() : QByteArray::fromBase64(b64);
      if (bytes.isEmpty() || bytes.size() > caps.maxChatImageBytes || !chatPictureOk(type, bytes, caps))
        return QStringLiteral("a picture is at most caps.maxChatImageBytes, its bytes of its type, its declared size "
                              "within caps.maxChatImageSide and caps.maxChatImagePixels");
      images.append({type, bytes});
    }
    if (text.isEmpty() && images.isEmpty()) return QStringLiteral("a message has words or a picture");
    return QString();
  }

  QByteArray chatPostBody(const QString& text, const QList<PairChatImage>& images) {
    QJsonArray list;
    for (const PairChatImage& i : images) list.append(QJsonObject{{"type", i.type}, {"data", QString::fromLatin1(i.bytes.toBase64())}});
    QJsonObject o{{"text", text}};
    if (!list.isEmpty()) o.insert("images", list);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
  }

}  // namespace stencil::net::pair
