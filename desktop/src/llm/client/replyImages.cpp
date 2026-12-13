#include "replyImages.hpp"

#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <array>
#include <utility>

namespace stencil::llm {

  namespace {
    // Each type's leading bytes; -1 matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
    // box size, then ftyp and a major brand checked against mp4Brands).
    const std::array<std::pair<const char*, QVector<int>>, 6> SIGNATURES = {{
        {"image/png", {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a}},
        {"image/jpeg", {0xff, 0xd8, 0xff}},
        {"image/webp", {0x52, 0x49, 0x46, 0x46, -1, -1, -1, -1, 0x57, 0x45, 0x42, 0x50}},
        {"image/gif", {0x47, 0x49, 0x46, 0x38, -1, 0x61}},
        {"video/mp4", {-1, -1, -1, -1, 0x66, 0x74, 0x79, 0x70}},
        {"video/webm", {0x1a, 0x45, 0xdf, 0xa3}},
    }};

    // Padded standard base64: whole quads by length, one flat alphabet, at most two `=` to end it. No regex:
    // one that repeats a 4-character group runs out of match stack 262,144 characters in.
    bool isBase64(QStringView s) {
      if (s.size() % 4 != 0) return false;
      for (int pad = 0; pad < 2 && s.endsWith(QLatin1Char('=')); ++pad) s.chop(1);
      for (const QChar c : s) {
        const ushort u = c.unicode();
        const bool digit = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9');
        if (!digit && u != '+' && u != '/') return false;
      }
      return true;
    }

    qint64 decodedBytes(const QString& b64) {
      int pad = 0;
      for (int i = b64.size() - 1; i >= 0 && b64.at(i) == QLatin1Char('='); --i) ++pad;
      return qint64(b64.size() / 4) * 3 - pad;
    }

    bool matches(const QVector<int>& sig, const QByteArray& bytes) {
      if (bytes.size() < sig.size()) return false;
      for (int i = 0; i < sig.size(); ++i)
        if (sig[i] >= 0 && quint8(bytes[i]) != sig[i]) return false;
      return true;
    }

    bool signedAs(const QString& type, const QVector<int>& sig, const QByteArray& bytes) {
      if (!matches(sig, bytes)) return false;
      if (type == QLatin1String("video/mp4"))
        return bytes.size() >= 12 && replyImageCaps().mp4Brands.contains(QString::fromLatin1(bytes.mid(8, 4)));
      if (type == QLatin1String("image/gif")) return bytes[4] == 0x37 || bytes[4] == 0x39;
      return true;
    }

    QJsonArray listOf(const QJsonValue& v) { return v.isArray() ? v.toArray() : QJsonArray(); }

    bool isOpenaiMedia(const QJsonValue& p) {
      const QString t = p.toObject().value("type").toString();
      return t == QLatin1String("image_url") || t == QLatin1String("video_url");
    }

    std::optional<ChatImage> openaiPart(const QJsonValue& p) {
      const QJsonObject o = p.toObject();
      const QJsonValue url =
          o.value(o.value("type").toString() == QLatin1String("video_url") ? "video_url" : "image_url");
      return replyImageOfUrl(url.isString() ? url : url.toObject().value("url"));
    }

    std::optional<ChatImage> anthropicImage(const QJsonObject& b) {
      const QJsonObject src = b.value("source").toObject();
      if (src.value("type").toString() != QLatin1String("base64")) return std::nullopt;
      return replyImageOf(src.value("media_type").toString(), src.value("data"));
    }

    QVector<std::optional<ChatImage>> ollamaParts(const QJsonObject& r) {
      QVector<std::optional<ChatImage>> out;
      for (const QJsonValue& d : listOf(r.value("message").toObject().value("images"))) out << replyImageOf(QString(), d);
      return out;
    }

    QVector<std::optional<ChatImage>> openaiParts(const QJsonObject& r) {
      QVector<std::optional<ChatImage>> out;
      const QJsonObject msg = listOf(r.value("choices")).at(0).toObject().value("message").toObject();
      for (const QJsonValue& p : listOf(msg.value("content")))
        if (isOpenaiMedia(p)) out << openaiPart(p);
      for (const QJsonValue& p : listOf(msg.value("images"))) out << openaiPart(p);
      return out;
    }

    QVector<std::optional<ChatImage>> serverParts(const QJsonObject& r) {
      QVector<std::optional<ChatImage>> out;
      for (const QJsonValue& i : listOf(r.value("images"))) {
        const QJsonObject o = i.toObject();
        out << replyImageOf(o.value("mediaType").toString(), o.value("data"));
      }
      return out;
    }

    QVector<std::optional<ChatImage>> anthropicParts(const QJsonObject& r) {
      QVector<std::optional<ChatImage>> out;
      for (const QJsonValue& b : listOf(r.value("content")))
        if (b.toObject().value("type").toString() == QLatin1String("image")) out << anthropicImage(b.toObject());
      return out;
    }
  }  // namespace

  const ReplyImageCaps& replyImageCaps() {
    static const ReplyImageCaps caps = [] {
      const QJsonObject o = providersCanon().value(QStringLiteral("replyImages")).toObject();
      ReplyImageCaps c;
      c.maxCount = o.value("maxCount").toInt();
      c.maxBytes = qint64(o.value("maxBytes").toDouble());
      c.maxClipBytes = qint64(o.value("maxClipBytes").toDouble());
      c.maxSide = o.value("maxSide").toInt();
      c.maxPixels = qint64(o.value("maxPixels").toDouble());
      for (const QJsonValue& t : o.value("mediaTypes").toArray()) c.mediaTypes << t.toString();
      for (const QJsonValue& t : o.value("clipTypes").toArray()) c.clipTypes << t.toString();
      for (const QJsonValue& t : o.value("mp4Brands").toArray()) c.mp4Brands << t.toString();
      return c;
    }();
    return caps;
  }

  QString sniffReplyImage(const QString& b64) {
    if (b64.size() < 16) return QString();
    const QString head = b64.left(16);
    if (!isBase64(head)) return QString();
    const QByteArray bytes = QByteArray::fromBase64(head.toLatin1());
    for (const QString& type : replyImageCaps().mediaTypes)
      for (const auto& [name, sig] : SIGNATURES)
        if (type == QLatin1String(name) && signedAs(type, sig, bytes)) return type;
    return QString();
  }

  bool isClipType(const QString& mediaType) { return replyImageCaps().clipTypes.contains(mediaType); }

  std::optional<ChatImage> replyImageOf(const QString& declared, const QJsonValue& data) {
    static const QRegularExpression space(QStringLiteral("\\s+"));
    const QString b64 = data.isString() ? data.toString().remove(space) : QString();
    if (b64.isEmpty() || decodedBytes(b64) > replyImageCaps().maxClipBytes || !isBase64(b64)) return std::nullopt;
    const QString sniffed = sniffReplyImage(b64);
    if (sniffed.isEmpty() || (!declared.isEmpty() && declared.toLower() != sniffed)) return std::nullopt;
    if (!isClipType(sniffed) && decodedBytes(b64) > replyImageCaps().maxBytes) return std::nullopt;
    return ChatImage{sniffed, b64.toLatin1()};
  }

  std::optional<ChatImage> replyImageOfUrl(const QJsonValue& url) {
    static const QRegularExpression dataUrl(QStringLiteral("^data:([a-z]+/[a-z0-9.+-]+);base64,(.*)$"),
                                            QRegularExpression::CaseInsensitiveOption |
                                                QRegularExpression::DotMatchesEverythingOption);
    if (!url.isString()) return std::nullopt;
    const QRegularExpressionMatch m = dataUrl.match(url.toString().trimmed());
    return m.hasMatch() ? replyImageOf(m.captured(1), m.captured(2)) : std::nullopt;
  }

  QVector<std::optional<ChatImage>> replyImageParts(const QString& wire, const QJsonObject& r) {
    using Parts = QVector<std::optional<ChatImage>>;
    static const QHash<QString, Parts (*)(const QJsonObject&)> PARTS = {
        {QStringLiteral("ollama"), ollamaParts},
        {QStringLiteral("openai"), openaiParts},
        {QStringLiteral("server"), serverParts},
        {QStringLiteral("anthropic"), anthropicParts},
    };
    const auto parts = PARTS.constFind(wire);
    return parts == PARTS.constEnd() ? Parts() : (*parts)(r);
  }

  void keepReplyImages(const QVector<std::optional<ChatImage>>& candidates, LlmReply& r) {
    for (const std::optional<ChatImage>& c : candidates) {
      if (c && r.images.size() < replyImageCaps().maxCount) r.images.append(*c);
      else ++r.dropped;
    }
  }

  std::optional<QString> openaiText(const QJsonValue& content) {
    if (content.isString()) return content.toString();
    if (!content.isArray()) return std::nullopt;
    QString text;
    for (const QJsonValue& p : content.toArray()) {
      const QJsonObject o = p.toObject();
      if (o.value("type").toString() == QLatin1String("text") && o.value("text").isString())
        text += o.value("text").toString();
    }
    return text;
  }

}  // namespace stencil::llm
