// The Pairing window's words — the band's status and why a pairing ended — and the Host page's
// Connected guests: a folding section (FoldSection.hpp) shown while a guest is in, a Connections-style row
// per guest — the connected dot, its name, what it may do (Viewer or Editor, §6b), the six digits the two of
// them show and a trash button that ends that guest's link alone (contracts/pair §5 `bye removed`). Browser twin: ui/pair/host/guests.js.
#include "FoldSection.hpp"
#include "PairDialog.hpp"
#include "iconSet.hpp"
#include "tipContent.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace stencil::gui {

  namespace {
    constexpr int ROW_GAP = 6;    // px between two guests' rows
    constexpr int DOT_PX = 13;    // the Connections window's status dot: a 9px disc in a 2px halo

    bool sameRow(const PairDialog::Peer& a, const PairDialog::Peer& b) {
      return a.id == b.id && a.name == b.name && a.verification == b.verification;
    }

    QPixmap connectedDot(qreal dpr) {
      const QColor c("#28a745");
      QPixmap pm(QSize(DOT_PX, DOT_PX) * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing, true);
      p.setPen(Qt::NoPen);
      QColor halo = c;
      halo.setAlphaF(0.18);
      p.setBrush(halo);
      p.drawEllipse(0, 0, DOT_PX, DOT_PX);
      p.setBrush(c);
      p.drawEllipse(2, 2, DOT_PX - 4, DOT_PX - 4);
      return pm;
    }
  }  // namespace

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
    label->setToolTip(tr("Verification code — the other side's Pairing window shows these same six digits. "
                         "If they differ, someone is between you: disconnect."));
    label->setAccessibleName(code.isEmpty() ? tr("Verification code") : tr("Verification code %1").arg(code));
  }

  QWidget* PairDialog::buildGuestSection(QWidget* tab) {
    guestSection = new QWidget(tab);
    auto* v = new QVBoxLayout(guestSection);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    guestFold = new FoldSection(this, tabs, guestSection, tr("Connected guests"), QStringLiteral("pairGuest"));
    v->addWidget(guestFold->head());
    guestScroll = new QScrollArea(guestFold->body());
    guestScroll->setObjectName(QStringLiteral("pairGuestScroll"));
    guestScroll->setFrameShape(QFrame::NoFrame);
    guestScroll->setWidgetResizable(true);
    guestScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    guestScroll->viewport()->setAutoFillBackground(false);
    auto* holder = new QWidget(guestScroll);
    holder->setAutoFillBackground(false);
    guestList = new QVBoxLayout(holder);
    guestList->setContentsMargins(0, 0, 0, 0);
    guestList->setSpacing(ROW_GAP);
    guestList->addStretch(1);
    guestScroll->setWidget(holder);
    guestFold->bodyLayout()->addWidget(guestScroll);
    v->addWidget(guestFold->body());
    guestSection->hide();
    return guestSection;
  }

  // The name is a peer's bytes: plain text, elided to the room the row leaves it, whole in its tooltip.
  QFrame* PairDialog::guestRow(const Peer& p) {
    const QString full = p.name.isEmpty() ? tr("Unnamed") : p.name;
    auto* row = new QFrame(guestScroll->widget());
    row->setObjectName(QStringLiteral("pairPeerRow"));
    auto* line = new QHBoxLayout(row);
    line->setContentsMargins(10, 6, 8, 6);
    line->setSpacing(8);
    auto* dot = new QLabel(row);
    dot->setObjectName(QStringLiteral("pairPeerDot"));
    dot->setPixmap(connectedDot(devicePixelRatioF()));
    dot->setToolTip(tr("Connected"));
    line->addWidget(dot, 0, Qt::AlignVCenter);
    auto* name = new QLabel(full, row);
    name->setObjectName(QStringLiteral("pairPeerName"));
    name->setTextFormat(Qt::PlainText);
    name->setProperty(FULL_TEXT_PROPERTY, full);
    name->setAccessibleName(full);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    name->installEventFilter(this);
    line->addWidget(name, 1, Qt::AlignVCenter);
    // The access and the code read as one pair (user report): 4px between them, the row's 8 elsewhere.
    auto* access = new QHBoxLayout;
    access->setContentsMargins(0, 0, 0, 0);
    access->setSpacing(4);
    access->addWidget(accessCombo(p.access, row, [this, id = p.id](const QString& a) {
      if (h.setGuestAccess) h.setGuestAccess(id, a);
    }), 0, Qt::AlignVCenter);
    if (!p.verification.isEmpty()) {
      auto* code = new QLabel(p.verification, row);
      code->setObjectName(QStringLiteral("pairPeerCode"));
      code->setTextFormat(Qt::PlainText);
      code->setTextInteractionFlags(Qt::TextSelectableByMouse);
      markVerification(code, p.verification);
      access->addWidget(code, 0, Qt::AlignVCenter);
    }
    line->addLayout(access);
    auto* remove = new QPushButton(row);
    remove->setObjectName(QStringLiteral("pairRemoveGuest"));
    makeModalDanger(remove);
    remove->setIconSize(QSize(15, 15));
    remove->setCursor(Qt::PointingHandCursor);
    remove->setAutoDefault(false);
    setTipBase(remove, tr("Disconnect this guest"));
    remove->setAccessibleName(tr("Remove %1").arg(full));
    connect(remove, &QPushButton::clicked, this, [this, remove, id = p.id] {
      gate(remove, false, tr("Disconnecting this guest…"));
      if (h.removeGuest) h.removeGuest(id);
      refresh();
    });
    line->addWidget(remove, 0, Qt::AlignVCenter);
    row->ensurePolished();   // measured in the skin's face from the start, not the default it was built in
    remove->ensurePolished();
    remove->setIcon(themedIcon(QStringLiteral("trash"), remove->palette().color(QPalette::ButtonText), 15));
    return row;
  }

  void PairDialog::elideName(QLabel* name) {
    const QString full = name->property(FULL_TEXT_PROPERTY).toString();
    const QString shown = name->fontMetrics().elidedText(full, Qt::ElideRight, std::max(1, name->width()));
    name->setText(shown);
    name->setToolTip(shown == full ? QString() : QStringLiteral("<p>%1</p>").arg(full.toHtmlEscaped()));
  }

  // Past GUEST_ROWS_SHOWN the list scrolls; fewer, it is as tall as its rows.
  void PairDialog::sizeGuestList() {
    const int n = int(std::min<qsizetype>(peerRows.size(), GUEST_ROWS_SHOWN));
    const int one = peerRows.isEmpty() ? 0 : peerRows.first().row->sizeHint().height();
    guestScroll->setFixedHeight(std::max(0, n * one + (n - 1) * ROW_GAP));
    guestScroll->setVerticalScrollBarPolicy(peerRows.size() > GUEST_ROWS_SHOWN ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    guestFold->body()->updateGeometry();   // two levels up: the page's hint lags otherwise (desktop-qt.md)
  }

  // Only the rows whose guest came or went change; the section shows while hosting with a guest in.
  bool PairDialog::syncPeers(const State& s) {
    const bool host = s.role == QLatin1String("host") && s.status == QLatin1String("hosting");
    const QList<Peer> want = host ? s.peers : QList<Peer>();
    bool changed = false;
    for (qsizetype i = peerRows.size() - 1; i >= 0; --i) {
      const Peer& had = peerRows[i].peer;
      if (std::any_of(want.begin(), want.end(), [&had](const Peer& p) { return sameRow(p, had); })) continue;
      QFrame* gone = peerRows.takeAt(i).row;
      // It leaves on the motion mode (user report), and the section waits for the last one before it folds.
      connect(gone, &QObject::destroyed, this, [this] { QTimer::singleShot(0, this, &PairDialog::refresh); });
      removeDustRow(gone, guestsMotion());   // deleted later: a row can go from inside its own button's click
      changed = true;
    }
    for (const Peer& p : want) {
      // A guest whose access moved keeps its row: only the select follows, so an open list is never torn down.
      const auto kept = std::find_if(peerRows.begin(), peerRows.end(), [&p](const PeerRow& r) { return sameRow(r.peer, p); });
      if (kept != peerRows.end()) {
        if (kept->peer.access != p.access) kept->access->setCurrentIndex(kept->access->findData(kept->peer.access = p.access));
        continue;
      }
      PeerRow r{p, guestRow(p)};
      r.access = r.row->findChild<QComboBox*>(QStringLiteral("pairAccess"));
      r.row->hide();
      guestList->insertWidget(guestList->count() - 1, r.row);
      showDustRow(r.row, true, guestsMotion());
      peerRows << r;
      changed = true;
    }
    guestFold->count()->setText(QString::number(peerRows.size()));
    if (changed) sizeGuestList();
    const int rowsShown = int(guestScroll->widget()->findChildren<QFrame*>(QStringLiteral("pairPeerRow"), Qt::FindDirectChildrenOnly).size());
    const bool slid = FoldSection::slide(guestSection, !peerRows.isEmpty() || rowsShown > peerRows.size(), this, tabs);
    return changed && !slid;
  }

}  // namespace stencil::gui
