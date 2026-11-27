#pragma once
// A WebRTC pairing's hand-over in codes (contracts/pair/pair-contract.md §8): the host's invite
// (the offer, a fresh secret and its name) and the guest's answer, each side's verification code,
// and the open link. Browser twin: browser/js/net/pair/rtc/invite.js.
#include "PairSignaling.hpp"
#include "RtcHandshake.hpp"

namespace stencil::net::pair {

  class RtcInvite : public PairInvite {
    Q_OBJECT
   public:
    RtcInvite(const QString& name, const RtcOptions& opts, QObject* parent);

    void accept(const QString& answerCode) override;
    void cancel() override;
    QString secret() const override { return secretText; }

   private:
    RtcHandshake* handshake;
    QString name;
    QString secretText;
    QString peerName;
    QString verification;
    bool used = false;
  };

  class RtcAnswer : public PairAnswer {
    Q_OBJECT
   public:
    RtcAnswer(const QString& offerCode, const QString& name, const RtcOptions& opts, QObject* parent);
    void cancel() override;

   private:
    void start(const QString& offerCode);

    RtcHandshake* handshake;
    QString name;
  };

  // The `rtc` options every invite and answer of this process starts with, the timings from pair.json.
  RtcOptions rtcOptions(const IceServers& ice);
  // Fills signaling()'s invite and answer with these.
  void installRtcSignaling();

}  // namespace stencil::net::pair
