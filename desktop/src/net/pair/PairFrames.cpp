#include "PairFrames.hpp"

#include <QJsonDocument>
#include <QtEndian>
#include <array>

namespace stencil::net::pair {

  namespace {
    struct Named {
      FrameType type;
      const char* name;
    };
    constexpr Named NAMES[] = {
        {FrameType::HELLO, "hello"},   {FrameType::WELCOME, "welcome"},   {FrameType::BYE, "bye"},
        {FrameType::REQUEST, "request"}, {FrameType::RESPONSE, "response"}, {FrameType::EVENT, "event"},
        {FrameType::CANCEL, "cancel"}, {FrameType::PING, "ping"},         {FrameType::PONG, "pong"},
    };

    // The wire byte of each type and the type of each byte, read off pair.json once.
    struct Ids {
      std::array<FrameType, 256> type{};
      std::array<uchar, 10> id{};
    };
    const Ids& ids() {
      static const Ids t = [] {
        Ids out;
        for (const Named& n : NAMES) {
          const int id = config().types.value(QLatin1String(n.name), -1);
          if (id < 0 || id > 255) continue;
          out.type[size_t(id)] = n.type;
          out.id[size_t(n.type)] = uchar(id);
        }
        return out;
      }();
      return t;
    }
  }  // namespace

  QString typeName(FrameType t) {
    for (const Named& n : NAMES)
      if (n.type == t) return QLatin1String(n.name);
    return QString();
  }

  FrameType typeNamed(const QString& name) {
    for (const Named& n : NAMES)
      if (name == QLatin1String(n.name)) return n.type;
    return FrameType::NONE;
  }

  bool isJsonType(FrameType t) {
    return t == FrameType::HELLO || t == FrameType::WELCOME || t == FrameType::BYE || t == FrameType::EVENT;
  }

  bool isEmptyType(FrameType t) {
    return t == FrameType::CANCEL || t == FrameType::PING || t == FrameType::PONG;
  }

  QByteArray encodeFrame(const Frame& f) {
    const int header = HEADER_BYTES;
    QByteArray out(header, '\0');
    auto* p = reinterpret_cast<uchar*>(out.data());
    p[0] = ids().id[size_t(f.type)];
    p[1] = static_cast<uchar>(f.fin ? config().finFlag : 0);
    qToBigEndian<quint32>(f.stream, p + 2);
    qToBigEndian<quint32>(static_cast<quint32>(f.payload.size()), p + 6);
    return out + f.payload;
  }

  bool decodeFrame(const QByteArray& bytes, const Caps& caps, Frame& out, QString& error) {
    const qsizetype header = HEADER_BYTES;
    const auto* p = reinterpret_cast<const uchar*>(bytes.constData());
    if (bytes.size() > caps.maxFrameBytes) error = QStringLiteral("frameTooLarge");
    else if (bytes.size() < header) error = QStringLiteral("badFrame");
    else if (qFromBigEndian<quint32>(p + 6) != quint64(bytes.size() - header)) error = QStringLiteral("lengthMismatch");
    else if (p[1] & ~config().finFlag) error = QStringLiteral("badFlags");
    else if ((out.type = ids().type[p[0]]) == FrameType::NONE) error = QStringLiteral("unknownType");
    if (!error.isEmpty()) return false;
    out.stream = qFromBigEndian<quint32>(p + 2);
    out.fin = (p[1] & config().finFlag) != 0;
    out.payload = bytes.mid(header);
    return true;
  }

  QList<QByteArray> chunkMessage(FrameType type, quint32 stream, const QByteArray& bytes, int maxChunk) {
    const int per = maxChunk - HEADER_BYTES;
    if (per < 1) return {};
    if (bytes.isEmpty()) return {encodeFrame({type, stream, true, QByteArray()})};
    QList<QByteArray> out;
    for (qsizetype at = 0; at < bytes.size(); at += per) {
      const qsizetype end = std::min<qsizetype>(bytes.size(), at + per);
      out << encodeFrame({type, stream, end == bytes.size(), bytes.mid(at, end - at)});
    }
    return out;
  }

  QByteArray jsonBytes(const QJsonObject& obj) { return QJsonDocument(obj).toJson(QJsonDocument::Compact); }

  QByteArray streamBody(const QByteArray& headJson, const QByteArray& body) {
    QByteArray len(4, '\0');
    qToBigEndian<quint32>(static_cast<quint32>(headJson.size()), len.data());
    return len + headJson + body;
  }

  bool jsonOverCaps(const QByteArray& bytes, const Caps& caps) {
    int depth = 0;
    qint64 values = 0;
    bool inString = false;
    for (qsizetype i = 0; i < bytes.size(); ++i) {
      const char b = bytes.at(i);
      if (inString) {
        if (b == '\\') ++i;
        else if (b == '"') inString = false;
      } else if (b == '"') {
        inString = true;
      } else if (b == '[' || b == '{') {
        if (++depth > caps.maxJsonDepth || ++values > caps.maxJsonValues) return true;
      } else if (b == ',') {
        if (++values > caps.maxJsonValues) return true;
      } else if ((b == ']' || b == '}') && --depth < 0) {
        return true;
      }
    }
    return false;
  }

  bool parseObject(const QByteArray& bytes, QJsonObject& out, const Caps& caps) {
    // Strict UTF-8 is judged here (the parser would mend a bad sequence), and a byte-order mark is no JSON.
    if (jsonOverCaps(bytes, caps) || !QByteArrayView(bytes).isValidUtf8()) return false;
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes.startsWith("\xef\xbb\xbf") ? bytes.mid(3) : bytes, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) return false;
    out = doc.object();
    return true;
  }

  bool focusOf(const QJsonObject& event, PairFocus& out) {
    const QJsonValue id = event.value("projectId");
    const int maxId = config().caps.maxIdChars;
    if (!id.isNull() && !(id.isString() && !id.toString().isEmpty() && charCount(id.toString()) <= maxId)) return false;
    const QJsonValue name = event.value("name");
    out.projectId = id.isNull() ? QString() : id.toString();
    out.name = out.projectId.isEmpty() || !name.isString()
                   ? QString()
                   : cleanPeerText(name.toString(), config().caps.maxProjectNameChars);
    return true;
  }

}  // namespace stencil::net::pair
