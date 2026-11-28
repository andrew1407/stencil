// The Pairing window's controls by role: one device pairs with one host at a time, so a tab the role
// rules out greys (Advanced stays while hosting: a new invite reads its STUN and TURN), and every control
// that rests says why in its tip's warning note. Browser twin: ui/pair/modal.js roleTabs.
#include "PairDialog.hpp"

#include <algorithm>
#include "tipContent.hpp"

#include <QCheckBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>

namespace stencil::gui {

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
    shareList->setEnabled(!guest);
    gate(shareAll, !guest && shareList->count() > 0, guest ? tr("Only the host shares projects") : tr("No saved projects to tick"));
    if (hosting) {   // the ticks are what the guests may open, a project the editor led them to included
      const QSignalBlocker quiet(shareList);
      for (int i = 0; i < shareList->count(); ++i) {
        QListWidgetItem* item = shareList->item(i);
        item->setCheckState(s.shared.contains(item->data(Qt::UserRole).toString()) ? Qt::Checked : Qt::Unchecked);
      }
      countShares();
    }
    gate(followBox, !guest, tr("Only the host leads its guests"));
    gate(chatShareBox, !guest, tr("Only the host shares its chat"));
    // One invite at a time: the next waits until this one's guest is in, or it is cancelled or spent.
    const bool open = minting || std::any_of(cards.begin(), cards.end(), [](const InviteCard& c) { return c.phase != Phase::WITHDRAWN; });
    const QString finish = tr("Finish the open invite first: let its guest in or cancel it");
    const QString noRoom = tr("No room for another guest; cancel an invite first");
    gate(inviteBtn, s.webrtc && !guest && !s.full && !open,
         !s.webrtc ? noRtc : guest ? tr("Only the host invites guests") : open ? finish : noRoom);
    for (InviteCard& c : cards) {
      const bool waiting = c.phase == Phase::WAITING;
      const bool pasted = !c.answer->text().trimmed().isEmpty();
      gate(c.letIn, s.webrtc && hosting && waiting && pasted,
           !s.webrtc ? noRtc : !waiting ? tr("This guest is connecting") : tr("Paste the guest's answer first"));
      gate(c.renew, s.webrtc && hosting && !s.full && !open, !s.webrtc ? noRtc : open ? finish : noRoom);
    }
    const bool offered = !offerIn->text().trimmed().isEmpty();
    gate(joinBtn, s.webrtc && !active && !joinWaiting && offered,
         !s.webrtc ? noRtc : joinWaiting ? tr("Waiting for the host; Cancel starts over")
                       : active ? busy : tr("Paste an invite code first"));
    if (auto* paste = findChild<QPushButton*>(QStringLiteral("pairPasteOffer")))
      gate(paste, s.webrtc && !active && !joinWaiting, !s.webrtc ? noRtc : joinWaiting ? tr("Waiting for the host; Cancel starts over") : busy);
  }

}  // namespace stencil::gui
