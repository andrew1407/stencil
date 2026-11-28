#pragma once
// How a pairing finds its link without naming a radio library: the invite and answer of a WebRTC
// pairing, each a factory the app installs at startup (empty in a build without it). The GUI and its
// suites see only these seams. Browser twin: the injected RTCPeerConnectionImpl of
// browser/js/net/pair/controller.js.
#include "PairConfig.hpp"
#include "PairLink.hpp"

#include <QObject>
#include <QString>
#include <functional>

namespace stencil::net::pair {

  class WindowRelay;

  // The host's WebRTC invite: `codeReady` once ICE gathering ends, then accept() of the answer opens the link
  // or `failed` says why — after `answered` the invite is spent (§8 Invites), before it a paste did not decode.
  class PairInvite : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;
    virtual void accept(const QString& answerCode) = 0;
    virtual void cancel() = 0;
    virtual QString secret() const = 0;

   signals:
    void codeReady(const QString& code);
    void answered();
    // The caller takes `link`.
    void accepted(stencil::net::pair::PairLink* link, const QString& peerName, const QString& verification);
    void failed(const QString& why);
  };

  // The guest's answer to an invite code: the code to send back, then the link once the host applied it.
  class PairAnswer : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;
    virtual void cancel() = 0;

   signals:
    void answerReady(const QString& code, const QString& secret, const QString& hostName,
                     const QString& verification);
    void linked(stencil::net::pair::PairLink* link);
    void failed(const QString& why);
  };

  // What an invite or answer gathers with: no STUN and no TURN = host candidates only.
  struct IceServers {
    QString stun;   // "stun:host:port"
    TurnServer turn;
  };

  struct PairSignaling {
    std::function<PairInvite*(const QString& name, const IceServers& ice, QObject* parent)> invite;
    std::function<PairAnswer*(const QString& offerCode, const QString& name, const IceServers& ice, QObject* parent)> answer;
    // The relay to this user's other windows on this machine; empty: a window lists no other windows.
    std::function<WindowRelay*(QObject* parent)> windows;
  };

  // The process's factories; main.cpp fills what the build carries.
  PairSignaling& signaling();

}  // namespace stencil::net::pair
