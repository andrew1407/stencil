#include "RtcInvite.hpp"
#include "PairCodes.hpp"
#include "PairConfig.hpp"
#include "RtcLink.hpp"

#include <QTimer>

namespace stencil::net::pair {

  RtcOptions rtcOptions(const IceServers& ice) {
    return RtcOptions{ice.stun, ice.turn, QString(), config().timing.gatherTimeoutMs, config().timing.helloTimeoutMs};
  }

  RtcInvite::RtcInvite(const QString& name, const RtcOptions& opts, QObject* parent)
      : PairInvite(parent), handshake(new RtcHandshake(RtcHandshake::Side::OFFER, opts, this)),
        name(name), secretText(newPairSecret()) {
    connect(handshake, &RtcHandshake::gathered, this, [this](const QString& sdp) {
      QString why;
      const QString code = encodeCode(CodeKind::OFFER, {{"sdp", sdp}, {"secret", secretText}, {"name", this->name}}, &why);
      if (code.isEmpty()) return emit failed(QStringLiteral("the offer could not be encoded (%1)").arg(why));
      emit codeReady(code);
    });
    connect(handshake, &RtcHandshake::opened, this, [this](RtcLink* link) { emit accepted(link, peerName, verification); });
    connect(handshake, &RtcHandshake::failed, this, &PairInvite::failed);
    QTimer::singleShot(0, this, [this] { handshake->start(); });
  }

  void RtcInvite::accept(const QString& answerCode) {
    if (used) return emit failed(QStringLiteral("this invite was already answered — make a new one"));
    QJsonObject answer;
    QString reason;
    if (!decodeCode(CodeKind::ANSWER, answerCode, answer, reason))
      return emit failed(QStringLiteral("invalid pairing code (%1)").arg(reason));
    used = true;
    emit answered();
    peerName = answer.value("name").toString();
    verification = verificationOfSdp(handshake->localSdp(), answer.value("sdp").toString());
    handshake->applyAnswer(answer.value("sdp").toString());
  }

  void RtcInvite::cancel() { handshake->cancel(); }

  RtcAnswer::RtcAnswer(const QString& offerCode, const QString& name, const RtcOptions& opts, QObject* parent)
      : PairAnswer(parent), handshake(new RtcHandshake(RtcHandshake::Side::ANSWER, opts, this)), name(name) {
    connect(handshake, &RtcHandshake::opened, this, [this](RtcLink* link) { emit linked(link); });
    connect(handshake, &RtcHandshake::failed, this, &PairAnswer::failed);
    QTimer::singleShot(0, this, [this, offerCode] { start(offerCode); });
  }

  void RtcAnswer::start(const QString& offerCode) {
    QJsonObject offer;
    QString reason;
    if (!decodeCode(CodeKind::OFFER, offerCode, offer, reason))
      return emit failed(QStringLiteral("invalid pairing code (%1)").arg(reason));
    const QString offerSdp = offer.value("sdp").toString();
    connect(handshake, &RtcHandshake::gathered, this, [this, offer, offerSdp](const QString& sdp) {
      QString why;
      const QString code = encodeCode(CodeKind::ANSWER, {{"sdp", sdp}, {"name", name}}, &why);
      if (code.isEmpty()) return emit failed(QStringLiteral("the answer could not be encoded (%1)").arg(why));
      emit answerReady(code, offer.value("secret").toString(), offer.value("name").toString(),
                       verificationOfSdp(sdp, offerSdp));
    });
    handshake->start(offerSdp);
  }

  void RtcAnswer::cancel() { handshake->cancel(); }

  void installRtcSignaling() {
    signaling().invite = [](const QString& name, const IceServers& ice, QObject* parent) -> PairInvite* {
      return new RtcInvite(name, rtcOptions(ice), parent);
    };
    signaling().answer = [](const QString& code, const QString& name, const IceServers& ice, QObject* parent) -> PairAnswer* {
      return new RtcAnswer(code, name, rtcOptions(ice), parent);
    };
  }

}  // namespace stencil::net::pair
