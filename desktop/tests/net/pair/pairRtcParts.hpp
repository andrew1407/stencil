#pragma once
// The WebRTC suites' ground: the event loop pumped until a condition holds, and one invite and answer
// traded by hand between two RtcHandshakes in this process, as a user pastes the codes.
#include "PairCodes.hpp"
#include "RtcInvite.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <functional>

namespace pairrtc {

  using namespace stencil::net::pair;

  inline bool pumpUntil(const std::function<bool()>& ready, int ms = 15000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QThread::msleep(2);
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ready();
  }

  struct Handover {
    QString offer, answer, secret, hostVerify, guestVerify, why;
    PairLink* hostLink = nullptr;
    PairLink* guestLink = nullptr;
  };

  // The two codes trade by hand, as a user pastes them; `rewrite` may edit the answer's SDP first.
  inline Handover handOver(QObject* owner, const RtcOptions& opts, const std::function<QString(QString)>& rewrite = {}) {
    Handover h;
    auto* invite = new RtcInvite(QStringLiteral("Host"), opts, owner);
    QObject::connect(invite, &PairInvite::codeReady, owner, [&h](const QString& c) { h.offer = c; });
    QObject::connect(invite, &PairInvite::failed, owner, [&h](const QString& w) { h.why = w; });
    QObject::connect(invite, &PairInvite::accepted, owner, [&h](PairLink* l, const QString&, const QString& v) {
      h.hostLink = l;
      h.hostVerify = v;
    });
    if (!pumpUntil([&h] { return !h.offer.isEmpty() || !h.why.isEmpty(); })) h.why = QStringLiteral("no offer");
    if (!h.why.isEmpty()) return h;
    auto* answer = new RtcAnswer(h.offer, QStringLiteral("Guest"), opts, owner);
    QObject::connect(answer, &PairAnswer::answerReady, owner, [&h](const QString& c, const QString& s, const QString&, const QString& v) {
      h.answer = c;
      h.secret = s;
      h.guestVerify = v;
    });
    QObject::connect(answer, &PairAnswer::failed, owner, [&h](const QString& w) { h.why = w; });
    QObject::connect(answer, &PairAnswer::linked, owner, [&h](PairLink* l) { h.guestLink = l; });
    if (!pumpUntil([&h] { return !h.answer.isEmpty() || !h.why.isEmpty(); })) h.why = QStringLiteral("no answer");
    if (!h.why.isEmpty()) return h;
    QString code = h.answer;
    if (rewrite) {
      QJsonObject payload;
      QString reason;
      decodeCode(CodeKind::ANSWER, code, payload, reason);
      payload.insert("sdp", rewrite(payload.value("sdp").toString()));
      code = encodeCode(CodeKind::ANSWER, payload);
    }
    invite->accept(code);
    if (!pumpUntil([&h] { return (h.hostLink && h.guestLink) || !h.why.isEmpty(); }) && h.why.isEmpty())
      h.why = QStringLiteral("the channel never opened");
    return h;
  }

}  // namespace pairrtc
