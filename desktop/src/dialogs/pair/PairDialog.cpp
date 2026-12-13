#include "PairDialog.hpp"
#include "FoldSection.hpp"
#include "PairConfig.hpp"
#include "PairInviteCards.hpp"
#include "PairJoinPage.hpp"
#include "PairPeerList.hpp"
#include "PairShareList.hpp"
#include "UnderlineTabBar.hpp"
#include "tipContent.hpp"
#include "../../support/easeWindowHeight.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyle>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace stencil::gui {

  PairDialog::PairDialog(Hooks hooks, const QList<ShareRow>& rows, QWidget* parent)
      : QDialog(parent), h(std::move(hooks)) {
    setObjectName(QStringLiteral("pairDialog"));
    chrome = installModalChrome(this, QStringLiteral("peers"), tr("Pairing"));
    buildBand(chrome.body);
    auto* strip = new UnderlineTabWidget(this);
    tabs = strip;
    tabs->setObjectName(QStringLiteral("pairTabs"));
    tabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    shareList = new PairShareList({h.state, h.share}, this);
    inviteCards = new PairInviteCards({h.state, h.invite, h.letIn, h.cancelInvite, h.inviteOpen, h.setInviteAccess,
                                       [this](const QString& t, bool failed) { say(t, failed); }, [this](const QString& t) { tell(t); },
                                       [this](const QString& t, const QString& what) { copyText(t, what); }, [this](QLineEdit* f) { pasteInto(f); },
                                       [this] { refresh(); }, [this] { return guestsMotion(); }, [this](int before) { connecting(before); }}, this);
    peerList = new PairPeerList({h.removeGuest, h.setGuestAccess, [this] { return guestsMotion(); }, [this] { refresh(); }}, this);
    joinPage = new PairJoinPage({h.join, h.leave, [this](const QString& t, bool failed) { say(t, failed); }, [this](const QString& t) { tell(t); },
                                 [this](const QString& t, const QString& what) { copyText(t, what); }, [this](QLineEdit* f) { pasteInto(f); },
                                 [this] { refresh(); }}, this);
    tabs->addTab(buildHostTab(rows), tr("Host"));
    tabs->addTab(joinPage->build(tabs), tr("Join"));
    advancedTab = new PairAdvancedTab(h.advanced, [this](const QString& n, bool failed) { say(n, failed); }, this);
    tabs->addTab(advancedTab, tr("Advanced"));
    strip->setTabGlyph(0, QStringLiteral("server"));
    strip->setTabGlyph(1, QStringLiteral("link"));
    strip->setTabGlyph(2, QStringLiteral("gear"));
    chrome.body->addWidget(tabs);
    note = new QLabel(this);
    note->setTextFormat(Qt::PlainText);
    note->setObjectName(QStringLiteral("pairNote"));
    note->setWordWrap(true);
    note->hide();
    chrome.body->addWidget(note);
    addModalFooter(chrome, tr("Pairing connects two Stencils directly, no server between — on this machine or this network."));
    setMinimumWidth(MODAL_WIDTH);
    connectingMs = stencil::net::pair::config().timing.helloTimeoutMs;
    refresh();
    fitToPage(this, tabs);
    connect(tabs, &QTabWidget::currentChanged, this, [this] { fitToPage(this, tabs); });
    // Return in a code field does what the button beside it does, never what a dialog's default would
    // (Close, Disconnect, the join's Cancel): no button here is one. A card's buttons are made so too.
    for (QPushButton* b : findChildren<QPushButton*>()) b->setAutoDefault(false);
    // The first thing to do is tick projects; left alone, focus lands on Close (ConnectDialog's url).
    QTimer::singleShot(0, tabs, [t = tabs] { t->currentWidget()->setFocus(); });
  }

  // Wrapped words take their height at the width the window HAS only once shown, before the reveal
  // photographs it; a popover's size is its overlay's until the next change eases both.
  void PairDialog::showEvent(QShowEvent* event) {
    support::relayout(this);   // the cards were measured before the window's polish gave them its font
    inviteCards->sizeCards();
    if (isWindow()) fitToPage(this, tabs, false);
    QDialog::showEvent(event);
  }

  void PairDialog::fitToPage(QDialog* dlg, QTabWidget* tabs, bool ease) {
    const int before = dlg->height();
    if (!dlg->isVisible()) dlg->resize(std::max(dlg->minimumWidth(), MODAL_WIDTH), before);   // not Qt's unshown 640
    support::relayout(dlg);
    support::hugTabPage(tabs);
    support::relayout(dlg);
    if (ease && dlg->isVisible() && FoldSection::sliding(dlg)) return;   // its end refits
    if (ease && dlg->isVisible()) return support::easeWindowHeight(dlg, support::naturalHeight(dlg), before);
    support::pinWidthMinimum(dlg);
    dlg->resize(dlg->width(), support::naturalHeight(dlg));
  }

  QPushButton* PairDialog::makeDisconnect(QWidget* band) {
    auto* b = new QPushButton(tr("Disconnect"), band);
    b->setObjectName(QStringLiteral("pairDisconnect"));
    makeModalDanger(b, QStringLiteral("x"));   // a cross, host or guest (user report): it ends the link, deletes nothing
    setTipBase(b, tr("End the pairing — a host keeps its projects; a guest keeps only what it made its own"));
    QSizePolicy keep = b->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    b->setSizePolicy(keep);
    b->hide();
    return b;
  }

  // One row, every part centred on it: the words, a guest's code, Disconnect, its room kept while hidden.
  void PairDialog::buildBand(QVBoxLayout* body) {
    auto* band = statusBand = new QWidget(this);
    band->setObjectName(QStringLiteral("pairBand"));
    auto* row = new QHBoxLayout(band);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    statusLabel = new QLabel(band);
    statusLabel->setTextFormat(Qt::PlainText);   // peer names are a peer's bytes
    statusLabel->setObjectName(QStringLiteral("pairStatus"));
    row->addWidget(statusLabel, 1, Qt::AlignVCenter);
    verifyLabel = new QLabel(band);
    verifyLabel->setObjectName(QStringLiteral("pairVerify"));
    verifyLabel->setTextFormat(Qt::PlainText);
    markVerification(verifyLabel, QString());
    verifyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    verifyLabel->hide();
    row->addWidget(verifyLabel, 0, Qt::AlignVCenter);
    disconnectBtn = makeDisconnect(band);
    connect(disconnectBtn, &QPushButton::clicked, this, [this] {
      if (joinPage->waiting()) return joinPage->cancel();   // a join still waiting ends as its Cancel does: this side's leave is no failure
      if (h.leave) h.leave();
      refresh();
    });
    row->addWidget(disconnectBtn, 0, Qt::AlignVCenter);
    body->addWidget(band);
  }

  void PairDialog::refresh() {
    if (closing) return;
    const State s = h.state ? h.state() : State();
    const bool active = s.status == QLatin1String("hosting") || s.status == QLatin1String("joining") ||
                        s.status == QLatin1String("joined");
    const bool hosting = active && s.role == QLatin1String("host");
    const bool guest = (active && s.role == QLatin1String("guest")) || joinPage->waiting();
    statusLabel->setText(statusText(s));
    const bool showCode = s.role == QLatin1String("guest") && active && !s.verification.isEmpty();
    if (showCode) {
      verifyLabel->setText(s.verification);
      markVerification(verifyLabel, s.verification);
    }
    bool moved = verifyLabel->isHidden() == showCode;
    moved |= showDustRow(statusBand, s.status != QLatin1String("idle"), pageMotion());   // browser peers.js: none while idle
    verifyLabel->setVisible(showCode);
    showControl(disconnectBtn, active, true, this);
    moved |= peerList->sync(s);
    moved |= showDustRow(hostRow, !active, pageMotion());   // browser hostTab.js #pair-host-actions
    if (connectingFrom >= 0) connectingFrom = std::min(connectingFrom, int(s.peers.size()));
    if (connectingFrom >= 0 && (!hosting || s.peers.size() > connectingFrom)) {
      connectingFrom = -1;
      sayIn(note, QString(), false);
      moved = true;
    }
    { const QSignalBlocker a(followBox), b(chatShareBox); followBox->setChecked(s.follow); chatShareBox->setChecked(s.chatShare); }
    moved |= inviteCards->sync(hosting);
    gateControls(s, active, hosting, guest);
    syncRoles(s, hosting, guest);
    advancedTab->refresh();
    if (moved) fitToPage(this, tabs);
    joinPage->syncCancel();
  }

  RowDust PairDialog::rowMotion(QDialog* dlg, QTabWidget* tabs, std::function<void()> also) {
    RowDust how;
    QPointer<QDialog> d(dlg);
    QPointer<QTabWidget> t(tabs);
    how.mover = [d] {
      return d ? d->findChild<QVariantAnimation*>(QLatin1String(support::WINDOW_HEIGHT_EASE), Qt::FindDirectChildrenOnly)
               : nullptr;
    };
    how.step = [t, also] {
      if (also) also();
      if (!t) return;
      t->currentWidget()->updateGeometry();   // the stack's cached hint of the page, before it is read
      support::hugTabPage(t);
    };
    // The ease ended a frame before the slide, at the layout's minimum of that frame: settle on the last.
    how.done = [d, t, also] {
      if (also) also();
      if (d && t) fitToPage(d, t);
    };
    return how;
  }

  RowDust PairDialog::pageMotion() { return rowMotion(this, tabs, [this] { inviteCards->sizeCards(); }); }

  RowDust PairDialog::guestsMotion() {
    RowDust how = pageMotion();
    how.pace = GUESTS_PACE;
    return how;
  }

  void PairDialog::sayIn(QLabel* note, const QString& text, bool failed) {
    note->setText(text);
    note->setProperty("failed", failed);
    note->style()->unpolish(note);
    note->style()->polish(note);
    note->setVisible(!text.isEmpty());
  }

  void PairDialog::say(const QString& text, bool failed) {
    connectingFrom = -1;
    sayIn(note, text, failed);
    fitToPage(this, tabs);
  }

  // The window's line goes quietly and the window refits a turn later, inside whatever ease this turn
  // starts (a card arriving): refit at once, it shrank for the line, then grew for the card.
  void PairDialog::tell(const QString& text) {
    const bool shown = !note->isHidden();
    sayIn(note, QString(), false);
    emit noticed(text);
    if (shown) QTimer::singleShot(0, this, [this] { fitToPage(this, tabs); });
  }

}  // namespace stencil::gui
