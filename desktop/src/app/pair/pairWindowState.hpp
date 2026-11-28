#pragma once
// What the pairing windows read of the controller: the band's words, each guest with the code that
// host and guest both show, whether WebRTC is built in, whether the guest cap is reached, whether
// the guests follow the host's editor; and the Advanced page's STUN address and session TURN login.
#include "PairController.hpp"
#include "PairHostStore.hpp"
#include "PairDialog.hpp"
#include "TurnLogin.hpp"

namespace stencil::gui {

  inline PairDialog::State pairWindowState(const PairController& c) {
    const PairController::State s = c.state();
    PairDialog::State w{s.role, s.status, s.peerName, s.verification, {}, c.webrtcAvailable(), c.full(), s.follow};
    w.endCode = s.endCode;
    w.chatShare = s.chatShare;
    if (const stencil::net::pair::PairSession* p = c.session(); p && p->store()) w.shared = p->store()->ids();
    for (const stencil::net::pair::PairHost::GuestView& g : s.peers) w.peers << PairDialog::Peer{g.name, g.verification, g.id, g.access};
    return w;
  }

  inline PairAdvancedTab::Hooks pairAdvancedHooks(PairController* c) {
    return PairAdvancedTab::Hooks{
        [c] { return c->stun; },
        [c](const QString& stun) { c->stun = stun; },
        [] { return TurnLogin::instance().login(); },
        [](const stencil::net::pair::TurnServer& login) { TurnLogin::instance().hold(login); },
        [] { TurnLogin::instance().forget(); },
    };
  }

}  // namespace stencil::gui
