// The Pairing window's words: the band's status, why a pairing ended, and what a verification code is for.
// Browser twins: ui/pair/peers.js, ui/pair/host/guests.js.
#include "PairDialog.hpp"

#include <QLabel>

namespace stencil::gui {

  QString PairDialog::statusText(const State& s) {
    // The guests list under the band names and counts them (user report): the band only says it hosts.
    if (s.status == QLatin1String("hosting")) return s.peers.isEmpty() ? tr("Hosting — waiting for a guest") : tr("Hosting");
    if (s.status == QLatin1String("joining")) return tr("Joining…");
    if (s.status == QLatin1String("joined"))
      return s.peerName.isEmpty() ? tr("Joined") : tr("Joined %1").arg(s.peerName);
    if (s.status != QLatin1String("ended") || s.role.isEmpty()) return tr("Not paired");
    const QString why = endReason(s.endCode);
    return why.isEmpty() ? tr("The pairing has ended") : tr("The pairing has ended — %1").arg(why);
  }

  // `leaving` says nothing: this side's own Disconnect ends with it too.
  QString PairDialog::endReason(const QString& code) {
    if (code == QLatin1String("removed")) return tr("the host removed you");
    if (code == QLatin1String("refused")) return tr("the host said no");
    if (code == QLatin1String("badSecret")) return tr("the invite did not match");
    if (code == QLatin1String("idle")) return tr("the other side went quiet");
    if (code == QLatin1String("linkLost")) return tr("the connection dropped");
    if (code == QLatin1String("tooManyGuests")) return tr("the host is full");
    return QString();
  }

  void PairDialog::markVerification(QLabel* label, const QString& code) {
    label->setToolTip(tr("Verification code — the other side's Pairing window shows these same eight digits. "
                         "If they differ, someone is between you: disconnect."));
    label->setAccessibleName(code.isEmpty() ? tr("Verification code") : tr("Verification code %1").arg(code));
  }

}  // namespace stencil::gui
