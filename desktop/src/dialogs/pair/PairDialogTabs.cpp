// The Pairing window's three pages: Host (following, the connected guests, the projects to share, then
// the invites by code) and Join (an invite code, then the answer to send back); Advanced is
// PairAdvancedTab. Browser twins: ui/pair/hostTab.js, joinTab.js.
#include "easeWindowHeight.hpp"
#include "iconSpin.hpp"
#include "PairDialog.hpp"
#include "ShimmerOverlay.hpp"
#include "tipContent.hpp"
#include "UnderlineTabBar.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int SECTION_GAP = 16;       // browser .pair-section-row: each side of the hairline
    constexpr int BUTTON_GAP = 8;         // between buttons on one row, as on an invite card

    QVBoxLayout* page(QWidget* w) {
      auto* v = new QVBoxLayout(w);
      v->setContentsMargins(0, 14, 0, 0);   // browser .oi-tabs margin-bottom
      v->setSpacing(BODY_SPACING);
      return v;
    }

    QHBoxLayout* buttonRow(std::initializer_list<QPushButton*> buttons) {
      auto* row = new QHBoxLayout;
      row->setContentsMargins(0, 0, 0, 0);
      row->setSpacing(BUTTON_GAP);   // a row in a gapless column would inherit its 0
      for (QPushButton* b : buttons) row->addWidget(b);
      row->addStretch(1);
      return row;
    }

    // A column whose rows carry their own gaps: a row sliding shut folds its gap with it.
    QVBoxLayout* tight() {
      auto* v = new QVBoxLayout;
      v->setContentsMargins(0, 0, 0, 0);
      v->setSpacing(0);
      return v;
    }

    QWidget* sectionRule(QWidget* parent) {
      auto* w = new QWidget(parent);
      auto* v = new QVBoxLayout(w);
      v->setContentsMargins(0, SECTION_GAP - BODY_SPACING, 0, SECTION_GAP - BODY_SPACING);
      v->addWidget(modalDivider(w));
      return w;
    }

    // A join's answer is spent once the join ends, however it ends: its box folds and its code goes
    // (browser joinTab.js showAnswer(false)).
    void foldAnswer(PairDialog* dlg, QTabWidget* tabs, QWidget* box, QLineEdit* out) {
      out->clear();
      if (showDustRow(box, false, PairDialog::rowMotion(dlg, tabs))) PairDialog::fitToPage(dlg, tabs);
    }
  }  // namespace

  QWidget* PairDialog::buildHostTab(const QList<ShareRow>& rows) {
    auto* tab = new QWidget(this);
    QVBoxLayout* v = page(tab);
    followBox = new QCheckBox(tr("Guests follow my editor"), tab);
    followBox->setObjectName(QStringLiteral("pairFollow"));
    setTipBase(followBox, tr("Every guest opens what this editor opens, and clears when it clears; what it opens is shared"));
    followBox->setProperty(NO_SHIMMER_PROPERTY, true);   // a plain check (browser .pair-follow)
    connect(followBox, &QCheckBox::toggled, this, [this](bool on) { if (h.setFollow) h.setFollow(on); });
    chatShareBox = new QCheckBox(tr("Share the assistant chat"), tab);
    chatShareBox->setObjectName(QStringLiteral("pairChatShare"));
    setTipBase(chatShareBox, tr("One assistant chat for this editor and every guest: each guest sees this editor's chat, what "
                                "it already holds too, and its own chat is set aside; this editor's assistant answers everyone. "
                                "A viewer may ask, but not change anything"));
    chatShareBox->setProperty(NO_SHIMMER_PROPERTY, true);
    connect(chatShareBox, &QCheckBox::toggled, this, [this](bool on) { if (h.setChatShare) h.setChatShare(on); });
    v->addWidget(followBox);
    v->addWidget(chatShareBox);
    QWidget* guests = buildGuestSection(tab);
    static_cast<QVBoxLayout*>(guests->layout())->insertWidget(0, sectionRule(guests));   // comes and goes with its section
    v->addWidget(guests);
    QVBoxLayout* shares = tight();
    shares->addWidget(sectionRule(tab));
    shares->addWidget(buildShares(tab, rows));
    hostBtn = new QPushButton(tr("Start hosting"), tab);
    hostBtn->setObjectName(QStringLiteral("pairHost"));
    makeModalCta(hostBtn, QStringLiteral("peers"));   // browser #pair-host-start: a plain .btn-icon-text, no .primary
    setTipBase(hostBtn, tr("Share the ticked projects with the guests you let in"));
    connect(hostBtn, &QPushButton::clicked, this, &PairDialog::startHosting);
    hostRow = new QWidget(tab);
    QHBoxLayout* start = buttonRow({hostBtn});
    start->setContentsMargins(0, BODY_SPACING, 0, 0);
    hostRow->setLayout(start);
    shares->addWidget(hostRow);
    v->addLayout(shares);
    v->addWidget(sectionRule(tab));
    if (h.windows.discover)
      v->addWidget(new PairWindowsSection(
          h.windows, this, tabs, tab,
          [this](const QString& a, QWidget* p, std::function<void(const QString&)> picked) { return accessCombo(a, p, std::move(picked)); },
          [this](const QString& text, bool failed) { say(text, failed); }));
    buildGuests(tab, v);
    return tab;
  }

  QWidget* PairDialog::buildJoinTab() {
    auto* tab = new QWidget(this);
    QVBoxLayout* v = page(tab);
    offerIn = codeField(tab, QStringLiteral("pairOfferIn"), tr("Paste the host's invite code"));
    connect(offerIn, &QLineEdit::returnPressed, this, [this] { if (joinBtn->isEnabled()) join(); });
    connect(offerIn, &QLineEdit::textChanged, this, &PairDialog::refresh);
    v->addWidget(offerIn);
    joinBtn = new QPushButton(tr("Join"), tab);
    joinBtn->setObjectName(QStringLiteral("pairJoin"));
    makeModalCta(joinBtn, QStringLiteral("link"));   // browser #pair-join: a plain .btn-icon-text with the link glyph
    setTipBase(joinBtn, tr("Answer the invite — then send the answer code back"));
    connect(joinBtn, &QPushButton::clicked, this, [this] { support::spinIconOnce(joinBtn); join(); });
    joinCancel = new QPushButton(tr("Cancel"), tab);
    joinCancel->setObjectName(QStringLiteral("pairJoinCancel"));
    setTipBase(joinCancel, tr("Stop waiting for the host"));
    makeModalDanger(joinCancel, QStringLiteral("x"));
    joinCancel->hide();
    connect(joinCancel, &QPushButton::clicked, this, &PairDialog::cancelJoin);
    auto* paste = new QPushButton(tr("Paste"), tab);
    paste->setObjectName(QStringLiteral("pairPasteOffer"));
    makeModalCta(paste, QStringLiteral("paste"));
    setTipBase(paste, tr("Paste the host's invite code from the clipboard"));
    connect(paste, &QPushButton::clicked, this, [this] { pasteInto(offerIn); });
    QVBoxLayout* tail = tight();
    tail->addLayout(buttonRow({joinBtn, paste, joinCancel}));
    answerBox = new QWidget(tab);
    auto* a = new QVBoxLayout(answerBox);
    a->setContentsMargins(0, BODY_SPACING, 0, 0);
    a->setSpacing(BODY_SPACING);
    a->addWidget(modalSectionLabel(tr("Answer for the host"), answerBox));
    answerOut = codeDisplay(answerBox, QStringLiteral("pairAnswerOut"));
    a->addWidget(answerOut);
    auto* copy = new QPushButton(tr("Copy answer code"), answerBox);
    copy->setObjectName(QStringLiteral("pairCopyAnswer"));
    makeModalCta(copy, QStringLiteral("copy"));
    setTipBase(copy, tr("Copy the answer code"));
    connect(copy, &QPushButton::clicked, this, [this] {
      copyText(answerOut->text(), tr("Answer code"));
      tell(tr("Answer code copied — send it back to the host"));
    });
    a->addLayout(buttonRow({copy}));
    answerBox->hide();
    tail->addWidget(answerBox);
    v->addLayout(tail);
    return tab;
  }

  void PairDialog::startHosting() {
    if (!h.host) return;
    QPointer<PairDialog> self(this);
    h.host(tickedIds(), [self](bool ok, QString result) {
      if (!self) return;
      if (ok) self->tell(tr("Hosting as %1 — make an invite for each guest").arg(result));
      else self->say(result, true);
      self->refresh();
    });
  }

  void PairDialog::join() {
    if (!h.join) return;
    QPointer<PairDialog> self(this);
    const int seq = ++joinSeq;
    joinWaiting = true;
    say(tr("Gathering this machine's addresses…"));
    h.join(
        offerIn->text().trimmed(),
        [self, seq](bool ok, QString result) {
          if (!self || self->joinSeq != seq) return;
          self->joinWaiting = ok;
          if (ok) {
            // The gathering line goes now: tell()'s refit a turn later measured the row mid-slide, and the window
            // stopped short of it, the footer riding over the answer until the slide's end refit.
            self->say(QString());
            self->answerOut->setText(result);
            self->answerOut->setCursorPosition(0);
            if (showDustRow(self->answerBox, true, rowMotion(self, self->tabs))) {
              fitToPage(self, self->tabs);
              // The open row stood in the page for that measure only: shut again until the slide's first frame,
              // or the page painted a frame taller than the window, over the footer.
              self->answerBox->setFixedHeight(0);
              support::relayout(self->tabs->currentWidget());   // the page's cached measure still held the open row
              support::hugTabPage(self->tabs);
            }
            self->copyText(result, tr("Answer code"));
            self->tell(tr("Answer code copied — send it back to the host"));
          } else {
            self->say(result, true);
          }
          self->refresh();
        },
        [self, seq](bool ok, QString result) {
          if (!self || self->joinSeq != seq) return;
          self->joinWaiting = false;
          foldAnswer(self, self->tabs, self->answerBox, self->answerOut);
          if (ok) self->offerIn->clear();   // spent with its answer; a refused one stays to be read against the host's
          // The joined toast is the controller's notice; a refusal says why in words, and this side's own `leaving` nothing.
          const QString why = ok ? QString() : endReason(result);
          self->say(why.isEmpty() ? QString() : tr("Couldn't join — %1").arg(why), !why.isEmpty());
          self->refresh();
        });
    refresh();
  }

  // The host may never answer: Cancel drops the answer and any link it opened, and the page starts over.
  void PairDialog::cancelJoin() {
    ++joinSeq;
    joinWaiting = false;
    if (h.leave) h.leave();
    foldAnswer(this, tabs, answerBox, answerOut);
    say(QString());
    refresh();
  }

}  // namespace stencil::gui
