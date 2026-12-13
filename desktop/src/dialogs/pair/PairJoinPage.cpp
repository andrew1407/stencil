// PairJoinPage (PairJoinPage.hpp): the Join page, its join and the answer it hands back, and how its
// controls rest. Browser twin: ui/pair/joinTab.js.
#include "PairJoinPage.hpp"
#include "easeWindowHeight.hpp"
#include "iconSpin.hpp"
#include "pairPageLayout.hpp"
#include "tipContent.hpp"
#include "UnderlineTabBar.hpp"

#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    // A join's answer is spent once the join ends, however it ends: its box folds and its code goes
    // (browser joinTab.js showAnswer(false)).
    void foldAnswer(QDialog* dlg, QTabWidget* tabs, QWidget* box, QLineEdit* out) {
      out->clear();
      if (showDustRow(box, false, PairDialog::rowMotion(dlg, tabs))) PairDialog::fitToPage(dlg, tabs);
    }
  }  // namespace

  QWidget* PairJoinPage::build(QTabWidget* tabs) {
    this->tabs = tabs;
    auto* tab = new QWidget(dlg);
    QVBoxLayout* v = pairPage::page(tab);
    offerIn = PairDialog::codeField(tab, QStringLiteral("pairOfferIn"), PairDialog::tr("Paste the host's invite code"));
    connect(offerIn, &QLineEdit::returnPressed, this, [this] { if (joinBtn->isEnabled()) join(); });
    connect(offerIn, &QLineEdit::textChanged, this, [this] { hooks.refresh(); });
    v->addWidget(offerIn);
    joinBtn = new QPushButton(PairDialog::tr("Join"), tab);
    joinBtn->setObjectName(QStringLiteral("pairJoin"));
    makeModalCta(joinBtn, QStringLiteral("link"));   // browser #pair-join: a plain .btn-icon-text with the link glyph
    setTipBase(joinBtn, PairDialog::tr("Answer the invite — then send the answer code back"));
    connect(joinBtn, &QPushButton::clicked, this, [this] { support::spinIconOnce(joinBtn); join(); });
    joinCancel = new QPushButton(PairDialog::tr("Cancel"), tab);
    joinCancel->setObjectName(QStringLiteral("pairJoinCancel"));
    setTipBase(joinCancel, PairDialog::tr("Stop waiting for the host"));
    makeModalDanger(joinCancel, QStringLiteral("x"));
    joinCancel->hide();
    connect(joinCancel, &QPushButton::clicked, this, &PairJoinPage::cancel);
    paste = new QPushButton(PairDialog::tr("Paste"), tab);
    paste->setObjectName(QStringLiteral("pairPasteOffer"));
    makeModalCta(paste, QStringLiteral("paste"));
    setTipBase(paste, PairDialog::tr("Paste the host's invite code from the clipboard"));
    connect(paste, &QPushButton::clicked, this, [this] { hooks.pasteInto(offerIn); });
    QVBoxLayout* tail = pairPage::tight();
    tail->addLayout(pairPage::buttonRow({joinBtn, paste, joinCancel}));
    answerBox = new QWidget(tab);
    auto* a = new QVBoxLayout(answerBox);
    a->setContentsMargins(0, BODY_SPACING, 0, 0);
    a->setSpacing(BODY_SPACING);
    a->addWidget(modalSectionLabel(PairDialog::tr("Answer for the host"), answerBox));
    answerOut = PairDialog::codeDisplay(answerBox, QStringLiteral("pairAnswerOut"));
    a->addWidget(answerOut);
    auto* copy = new QPushButton(PairDialog::tr("Copy answer code"), answerBox);
    copy->setObjectName(QStringLiteral("pairCopyAnswer"));
    makeModalCta(copy, QStringLiteral("copy"));
    setTipBase(copy, PairDialog::tr("Copy the answer code"));
    connect(copy, &QPushButton::clicked, this, [this] {
      hooks.copyText(answerOut->text(), PairDialog::tr("Answer code"));
      hooks.tell(PairDialog::tr("Answer code copied — send it back to the host"));
    });
    a->addLayout(pairPage::buttonRow({copy}));
    answerBox->hide();
    tail->addWidget(answerBox);
    v->addLayout(tail);
    return tab;
  }

  void PairJoinPage::join() {
    if (!hooks.join) return;
    QPointer<PairJoinPage> self(this);
    const int seq = ++joinSeq;
    joinWaiting = true;
    hooks.say(PairDialog::tr("Gathering this machine's addresses…"), false);
    hooks.join(
        offerIn->text().trimmed(),
        [self, seq](bool ok, QString result) {
          if (!self || self->joinSeq != seq) return;
          self->joinWaiting = ok;
          if (ok) {
            // The gathering line goes now: tell()'s refit a turn later measured the row mid-slide, and the window
            // stopped short of it, the footer riding over the answer until the slide's end refit.
            self->hooks.say(QString(), false);
            self->answerOut->setText(result);
            self->answerOut->setCursorPosition(0);
            if (showDustRow(self->answerBox, true, PairDialog::rowMotion(self->dlg, self->tabs))) {
              PairDialog::fitToPage(self->dlg, self->tabs);
              // The open row stood in the page for that measure only: shut again until the slide's first frame,
              // or the page painted a frame taller than the window, over the footer.
              self->answerBox->setFixedHeight(0);
              support::relayout(self->tabs->currentWidget());   // the page's cached measure still held the open row
              support::hugTabPage(self->tabs);
            }
            self->hooks.copyText(result, PairDialog::tr("Answer code"));
            self->hooks.tell(PairDialog::tr("Answer code copied — send it back to the host"));
          } else {
            self->hooks.say(result, true);
          }
          self->hooks.refresh();
        },
        [self, seq](bool ok, QString result) {
          if (!self || self->joinSeq != seq) return;
          self->joinWaiting = false;
          foldAnswer(self->dlg, self->tabs, self->answerBox, self->answerOut);
          if (ok) self->offerIn->clear();   // spent with its answer; a refused one stays to be read against the host's
          // The joined toast is the controller's notice; a refusal says why in words, and this side's own `leaving` nothing.
          const QString why = ok ? QString() : PairDialog::endReason(result);
          self->hooks.say(why.isEmpty() ? QString() : PairDialog::tr("Couldn't join — %1").arg(why), !why.isEmpty());
          self->hooks.refresh();
        });
    hooks.refresh();
  }

  void PairJoinPage::cancel() {
    ++joinSeq;
    joinWaiting = false;
    if (hooks.leave) hooks.leave();
    foldAnswer(dlg, tabs, answerBox, answerOut);
    hooks.say(QString(), false);
    hooks.refresh();
  }

  void PairJoinPage::gate(const PairDialog::State& s, bool active, const QString& busy, const QString& noRtc) {
    const bool offered = !offerIn->text().trimmed().isEmpty();
    PairDialog::gate(joinBtn, s.webrtc && !active && !joinWaiting && offered,
                     !s.webrtc ? noRtc : joinWaiting ? PairDialog::tr("Waiting for the host; Cancel starts over")
                                   : active ? busy : PairDialog::tr("Paste an invite code first"));
    PairDialog::gate(paste, s.webrtc && !active && !joinWaiting,
                     !s.webrtc ? noRtc : joinWaiting ? PairDialog::tr("Waiting for the host; Cancel starts over") : busy);
  }

  void PairJoinPage::syncCancel() { joinCancel->setVisible(joinWaiting); }

}  // namespace stencil::gui
