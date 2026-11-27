// hello.json's walker (contracts/pair/pair-contract.md §5): a host holding an invite's secret and some guests
// already welcomed answers one raw hello with a welcome, the name kept as the corpus says, or closes the link
// with the corpus's code; and a guest taking each `welcomes` case from a raw host. Browser twin:
// browser/tests/net/pair/hello.test.js.
#include "pairCorpusParts.hpp"

#include "PairFrames.hpp"
#include "PairHost.hpp"
#include "PairHostStore.hpp"
#include "PairLink.hpp"
#include "PairTunnel.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

using namespace stencil::net::pair;

namespace paircorpus {

  namespace {
    bool pumpUntil(const std::function<bool()>& ready, int ms = 2000) {
      QElapsedTimer t;
      t.start();
      while (!ready() && t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QThread::msleep(1);
      }
      return ready();
    }

    // One raw peer's hello on its own link: "welcome", or the code its link closed with.
    QString greet(PairHost& host, const QString& secret, const QJsonObject& hello) {
      const auto [hostEnd, guestEnd] = loopbackPair(nullptr);
      PairHost::LinkOptions opts;
      opts.secret = secret;
      host.addLink(hostEnd, opts);
      bool welcomed = false;
      QObject::connect(guestEnd, &PairLink::message, guestEnd, [&welcomed](const QByteArray& bytes) {
        Frame f;
        QString error;
        welcomed = welcomed || (decodeFrame(bytes, config().caps, f, error) && f.type == FrameType::WELCOME);
      });
      guestEnd->send(encodeFrame({FrameType::HELLO, 0, true, jsonBytes(hello)}));
      pumpUntil([&] { return welcomed || guestEnd->isClosed(); });
      const QString out = welcomed ? QStringLiteral("welcome") : guestEnd->closeCode();
      QObject::disconnect(guestEnd, nullptr, nullptr, nullptr);
      return out;
    }
    // hello.json `welcomes`: a raw host answers the guest's hello with the case's welcome (twice when it says).
    void walkWelcomes(const QJsonArray& cases) {
      for (const QJsonValue& v : cases) {
        const QJsonObject e = v.toObject(), want = e.value("expect").toObject();
        const QString name = e.value("name").toString();
        QObject owner;
        const auto [hostEnd, guestEnd] = loopbackPair(&owner);
        QObject::connect(hostEnd, &PairLink::message, hostEnd, [hostEnd, e](const QByteArray& bytes) {
          Frame f;
          QString error;
          if (!decodeFrame(bytes, config().caps, f, error) || f.type != FrameType::HELLO) return;
          for (int i = 0; i < (e.value("twice").toBool() ? 2 : 1); ++i)
            hostEnd->send(encodeFrame({FrameType::WELCOME, 0, true, jsonBytes(e.value("welcome").toObject())}));
        });
        auto* guest = new PairTunnel(guestEnd, {QStringLiteral("Ann"), QStringLiteral("c1"), QStringLiteral("AQEBAQEBAQEBAQEBAQEBAQ")}, &owner);
        QString closed;
        QObject::connect(guest, &PairTunnel::ended, &owner, [&closed](const QString& code) { closed = code; });
        bool opened = false;
        guest->open([&opened](bool, const QString&) { opened = true; });
        pumpUntil([&] { return opened && (e.value("twice").toBool() ? !closed.isEmpty() : true); }, 500);
        pumpUntil([] { return false; }, 20);
        if (want.contains("close")) {
          check(closed == want.value("close").toString(),
                qPrintable("welcome " + name + " closes " + want.value("close").toString() + " (got '" + closed + "')"));
          continue;
        }
        check(closed.isEmpty() && guest->getHostName() == want.value("name").toString() &&
                  guest->getAddress() == pairAddress(want.value("linkId").toString()) &&
                  guest->getAccess() == want.value("access").toString(),
              qPrintable("welcome " + name + " is kept as pinned"));
      }
    }
  }  // namespace

  void walkHello() {
    const QJsonObject c = corpus("pair/hello.json");
    for (const QJsonValue& v : c.value("cases").toArray()) {
      const QJsonObject e = v.toObject();
      const QString name = e.value("name").toString(), secret = e.value("secret").toString();
      PairHostStore store({});
      PairHost host(&store, QStringLiteral("Host"), nullptr);
      const QJsonObject friendly{{"v", config().protocolVersion}, {"name", "Other"}, {"clientId", "c0"}, {"secret", "s0"}};
      for (int i = 0; i < e.value("guests").toInt(); ++i) greet(host, QStringLiteral("s0"), friendly);
      const QString got = greet(host, secret, e.value("hello").toObject());
      const QJsonObject want = e.value("expect").toObject();
      if (want.contains("close")) {
        check(got == want.value("close").toString(), qPrintable("hello " + name + " closes " + want.value("close").toString() + " (got " + got + ")"));
        continue;
      }
      const auto peers = host.guests();
      check(got == QLatin1String("welcome") && !peers.isEmpty() && peers.last().name == want.value("name").toString(),
            qPrintable("hello " + name + " is welcomed as " + want.value("name").toString() + " (got " + got + ")"));
    }
    check(!c.value("welcomes").toArray().isEmpty(), "hello.json pins the guest's side of the welcome");
    walkWelcomes(c.value("welcomes").toArray());
  }

}  // namespace paircorpus
