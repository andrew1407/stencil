// The pairing corpus suite: common/fixtures/pair/frames.json (encode, decodeErrors, chunk, bodies
// and receive) through the real PairFrames and PairReassembler, then the codes, routes and the
// pair address (contracts/pair/pair-contract.md). Headless, no network.
#include "PairFrames.hpp"
#include "PairReassembler.hpp"
#include "PairResponder.hpp"
#include "pairCorpusParts.hpp"

#include <QCoreApplication>
#include <QSet>

using namespace stencil::net::pair;

namespace paircorpus {

  void walkFrames() {
    const QJsonObject c = corpus("pair/frames.json");
    const Caps caps = config().caps;
    for (const QJsonValue& v : c.value("encode").toArray()) {
      const QJsonObject e = v.toObject(), f = e.value("frame").toObject();
      const QString name = e.value("name").toString();
      const Frame want{typeNamed(f.value("type").toString()), quint32(f.value("stream").toDouble()),
                       f.value("fin").toBool(), hex(f.value("payloadHex"))};
      check(encodeFrame(want) == hex(e.value("hex")), qPrintable("encode " + name));
      Frame got;
      QString error;
      const bool ok = decodeFrame(hex(e.value("hex")), caps, got, error);
      check(ok && got.type == want.type && got.stream == want.stream && got.fin == want.fin &&
                got.payload == want.payload,
            qPrintable("decode " + name));
    }
    for (const QJsonValue& v : c.value("decodeErrors").toArray()) {
      const QJsonObject e = v.toObject();
      Frame got;
      QString error;
      const bool ok = decodeFrame(hex(e.value("hex")), capsWith(e.value("caps").toObject()), got, error);
      const QString want = e.value("error").toString();
      check(!ok && error == want, qPrintable(QStringLiteral("decode error %1: %2 (got %3)")
                                                 .arg(e.value("name").toString(), want, error)));
    }
    for (const QJsonValue& v : c.value("chunk").toArray()) {
      const QJsonObject e = v.toObject();
      const QList<QByteArray> frames = chunkMessage(typeNamed(e.value("type").toString()),
                                                    quint32(e.value("stream").toDouble()), hex(e.value("bytesHex")),
                                                    e.value("maxChunk").toInt());
      QList<QByteArray> want;
      for (const QJsonValue& h : e.value("framesHex").toArray()) want << hex(h);
      check(frames == want, qPrintable("chunk " + e.value("name").toString()));
    }
    for (const QJsonValue& v : c.value("bodies").toArray()) {
      const QJsonObject e = v.toObject();
      check(streamBody(e.value("headText").toString().toUtf8(), hex(e.value("bodyHex"))) == hex(e.value("hex")),
            qPrintable("body " + e.value("name").toString()));
    }
  }

  namespace {
    QJsonObject view(const PairMessage& m) {
      QJsonObject o{{"type", typeName(m.type)}, {"stream", double(m.stream)}};
      if (isJsonType(m.type)) o.insert("json", m.json);
      if (m.type == FrameType::REQUEST || m.type == FrameType::RESPONSE) {
        o.insert("head", m.head);
        o.insert("bodyHex", QString::fromLatin1(m.body.toHex()));
        if (m.bodiless) o.insert("dropped", true);
      }
      return o;
    }
  }  // namespace

  void walkReceive() {
    const QJsonObject c = corpus("pair/frames.json");
    for (const QJsonValue& v : c.value("receive").toArray()) {
      const QJsonObject e = v.toObject();
      const QString name = e.value("name").toString();
      QSet<quint32> awaiting;
      for (const QJsonValue& s : e.value("awaiting").toArray()) awaiting.insert(quint32(s.toDouble()));
      const bool admitted = e.value("admitted").toBool(true);
      QSet<quint32> pictures;   // the awaited streams that asked a chat picture, held to caps.maxChatImageBytes (§4)
      for (const QJsonValue& s : e.value("pictures").toArray()) pictures.insert(quint32(s.toDouble()));
      const Caps caps = capsWith(e.value("caps").toObject());
      PairReassembler rx(e.value("role").toString() == QLatin1String("host") ? Role::HOST : Role::GUEST,
                         caps, [awaiting](quint32 s) { return awaiting.contains(s); }, [admitted] { return admitted; });
      rx.bodyCap = [pictures, caps](quint32 s) { return pictures.contains(s) ? caps.maxChatImageBytes : caps.maxBodyBytes; };
      if (e.value("access").toString() == QLatin1String("view"))   // §6b: a viewer's body the host may not take is dropped
        rx.wanted = [](const QJsonObject& h) { return viewerMay(h.value("method").toString(), h.value("path").toString()); };
      for (const QJsonValue& s : e.value("cancelled").toArray()) rx.forget(quint32(s.toDouble()));
      QJsonArray got;
      QString error;
      for (const QJsonValue& f : e.value("frames").toArray()) {
        const Received r = rx.push(hex(f));
        if (!r.error.isEmpty()) {
          error = r.error;
          break;
        }
        if (r.done) got.append(view(r.msg));
      }
      if (e.contains("error")) {
        check(error == e.value("error").toString(),
              qPrintable(QStringLiteral("receive %1 closes with %2 (got '%3')").arg(name, e.value("error").toString(), error)));
        continue;
      }
      QJsonArray want = e.value("expect").toArray();
      if (e.value("expectUnordered").toBool()) {
        bool all = got.size() == want.size();
        for (const QJsonValue& w : want) all = all && got.contains(w);
        check(error.isEmpty() && all, qPrintable("receive " + name));
        continue;
      }
      check(error.isEmpty(), qPrintable("receive " + name + " raises nothing (" + error + ")"));
      checkJsonEq(got, want, "receive " + name);
    }
  }

}  // namespace paircorpus

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  check(config().loaded, "common/config/pair.json reads from the qrc");
  QFile raw(QStringLiteral(":/config/pair.json"));
  const QJsonObject timing = raw.open(QIODevice::ReadOnly)
      ? QJsonDocument::fromJson(raw.readAll()).object().value(QLatin1String("timing")).toObject() : QJsonObject();
  const Timing& t = config().timing;
  const QList<int> read{t.pingIntervalMs, t.idleTimeoutMs, t.helloTimeoutMs, t.requestTimeoutMs, t.gatherTimeoutMs, t.inviteTtlMs};
  const QStringList keys{"pingIntervalMs", "idleTimeoutMs", "helloTimeoutMs", "requestTimeoutMs", "gatherTimeoutMs", "inviteTtlMs"};
  bool same = timing.size() == keys.size();
  for (int i = 0; i < keys.size(); ++i) same = same && timing.value(keys[i]).toInt() == read[i] && read[i] > 0;
  check(same, "every timing key of pair.json is read, inviteTtlMs included");
  Caps shallow = config().caps, few = config().caps;
  shallow.maxJsonDepth = 1;
  few.maxJsonValues = 3;
  check(jsonOverCaps("]]]{{{}}}", shallow) && jsonOverCaps("{}]{", config().caps) && !jsonOverCaps("{\"a\":\"]]\"}", shallow),
        "the depth scan refuses a close with no level open");
  check(!jsonOverCaps("{\"a\":[1,2]}", few) && jsonOverCaps("{\"a\":[1,2,3]}", few) && !jsonOverCaps("{\"a\":\"[,,,{\"}", few),
        "the same scan counts each `[`, `{` and `,` outside a string against caps.maxJsonValues");
  paircorpus::walkFrames();
  paircorpus::walkReceive();
  paircorpus::walkCodes();
  paircorpus::walkRoutes();
  paircorpus::walkHello();
  paircorpus::checkAddress();
  paircorpus::checkCharges();
  paircorpus::checkChatBusyFirst();
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
