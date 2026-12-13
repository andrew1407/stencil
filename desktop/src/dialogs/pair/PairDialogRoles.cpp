// The Pairing window's controls by role: one device pairs with one host at a time, so a tab the role
// rules out greys (Advanced stays while hosting: a new invite reads its STUN and TURN), and every control
// that rests says why in its tip's warning note; and what a let-in guest's line and a closing window end.
// Browser twin: ui/pair/modal.js roleTabs.
#include "PairDialog.hpp"
#include "PairInviteCards.hpp"
#include "PairJoinPage.hpp"
#include "PairShareList.hpp"

#include <algorithm>
#include "tipContent.hpp"

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>

namespace stencil::gui {

  PairDialog::~PairDialog() {
    closing = true;   // each withdrawal below is the controller's `changed`: a window going re-reads nothing for it
    inviteCards->withdrawAll();
    // A closed window keeps nothing (user report): an answer still waiting on its host is withdrawn too.
    if (joinPage->waiting() && h.leave) h.leave();
  }

  void PairDialog::connecting(int before) {
    connectingFrom = before;   // refresh() clears it once the guest is in
    // A hello that never lands ends on the host's own clock and says nothing: the line goes with it.
    QTimer::singleShot(connectingMs, this, [this, words = note->text()] {
      if (connectingFrom >= 0 && note->text() == words) say(QString());
    });
  }

  void PairDialog::gate(QWidget* w, bool on, const QString& why) {
    setTipReason(w, on ? QString() : why);
    w->setEnabled(on);
  }

  void PairDialog::syncRoles(const State&, bool hosting, bool guest) {
    const QString why = hosting ? tr("This Stencil is hosting; disconnect first")
                                : tr("This Stencil has joined a host; disconnect first");
    const QString bases[] = {tr("Share projects and let guests in"), tr("Join a host with its invite code"),
                             tr("A STUN address and a TURN relay, to pair across networks")};
    const bool off[] = {guest, hosting, guest};
    const int was = tabs->currentIndex();   // Qt moves off a greyed tab to its next neighbour, not the role's
    for (int i = 0; i < tabs->count() && i < 3; ++i) {
      tabs->setTabEnabled(i, !off[i]);
      tabs->setTabToolTip(i, composeControlTitle(bases[i], QString(), off[i], why));
    }
    if (was >= 0 && was < 3 && off[was]) tabs->setCurrentIndex(hosting ? 0 : 1);
  }

  void PairDialog::gateControls(const State& s, bool active, bool hosting, bool guest) {
    const QString noRtc = tr("This build of Stencil carries no WebRTC");
    const QString joinedHost = tr("This Stencil has joined a host; disconnect first");
    const QString isHosting = tr("This Stencil is hosting; disconnect first");
    const QString busy = guest ? joinedHost : isHosting;
    gate(hostBtn, !active, busy);
    shareList->gate(s, hosting, guest);
    gate(followBox, !guest, tr("Only the host leads its guests"));
    gate(chatShareBox, !guest, tr("Only the host shares its chat"));
    inviteCards->gate(s, hosting, guest, noRtc);
    joinPage->gate(s, active, busy, noRtc);
  }

}  // namespace stencil::gui
