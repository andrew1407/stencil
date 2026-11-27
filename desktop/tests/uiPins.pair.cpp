// The rendered appearance pins of the two pairing windows (dialogs/pair/): not yet paired, each on
// its first tab with only the status in the band; Projects to share folded over seven projects;
// hosting with two open invites, Join greyed; hosting two guests under Connected guests; the Join
// tab once a join produced the answer code to send back; and Advanced with a TURN login held.
#include "PairDialog.hpp"
#include "uiPins.states.hpp"

#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QtTest/QTest>

using namespace stencil::gui;

#include "support/uiPin.hpp"

namespace {
  PairDialog::State stateOf(const QString& status, const QString& role = QString()) {
    PairDialog::State s;
    s.status = status;
    s.role = role;
    s.webrtc = true;
    return s;
  }

  void pinShown(const char* name, QDialog& dlg) {
    dlg.show();
    waitUntil([&dlg] { return dlg.isVisible(); });
    pumpFor(150);
    pin(name, &dlg);
    dlg.reject();
  }

  const QList<PairDialog::ShareRow> ROWS{{QStringLiteral("p1"), QStringLiteral("alpha"), true},
                                         {QStringLiteral("p2"), QStringLiteral("beta")}};
}  // namespace

void pinPairDialogs() {
  {
    PairDialog::Hooks h;
    h.state = [] { return stateOf(QStringLiteral("idle")); };
    PairDialog dlg(h, ROWS);
    pinShown("pair-dialog", dlg);
  }
  {
    PairDialog::Hooks h;
    h.state = [] { return stateOf(QStringLiteral("idle")); };
    QList<PairDialog::ShareRow> seven = ROWS;
    for (int i = 3; i <= 7; ++i) seven << PairDialog::ShareRow{QStringLiteral("p%1").arg(i), QStringLiteral("project %1").arg(i)};
    PairDialog dlg(h, seven);
    pinShown("pair-dialog-folded", dlg);
  }
  {
    PairDialog::Hooks h;
    h.state = [] { return stateOf(QStringLiteral("hosting"), QStringLiteral("host")); };
    int made = 0;
    h.invite = [&made](PairDialog::Made done) {
      ++made;
      done(true, made, QStringLiteral("STENCIL-OFFER-1:pin%1").arg(made));
    };
    PairDialog dlg(h, ROWS);
    dlg.findChild<QPushButton*>(QStringLiteral("pairInvite"))->click();   // one open invite: New invite then rests
    dlg.findChild<QLineEdit*>(QStringLiteral("pairAnswerIn"))->setText(QStringLiteral("STENCIL-ANSWER-1:pin"));
    pinShown("pair-dialog-guests", dlg);
  }
  {
    PairDialog::Hooks h;
    h.state = [] {
      PairDialog::State s = stateOf(QStringLiteral("hosting"), QStringLiteral("host"));
      s.peers = {{QStringLiteral("Studio-Mac"), QStringLiteral("482913"), 1}, {QStringLiteral("box"), QStringLiteral("107364"), 2}};
      return s;
    };
    PairDialog dlg(h, ROWS);
    pinShown("pair-dialog-peers", dlg);
  }
  {
    PairDialog::Hooks h;
    h.state = [] { return stateOf(QStringLiteral("idle")); };
    h.join = [](const QString&, PairDialog::Done answered, PairDialog::Done) {
      answered(true, QStringLiteral("STENCIL-ANSWER-1:eyJ2IjoxLCJzZHAiOiJ2PTBcclxubz0tIDQ2MTIzIDIgSU4gSVA0In0"));
    };
    PairDialog dlg(h, ROWS);
    dlg.findChild<QTabWidget*>(QStringLiteral("pairTabs"))->setCurrentIndex(1);
    dlg.findChild<QLineEdit*>(QStringLiteral("pairOfferIn"))->setText(QStringLiteral("STENCIL-OFFER-1:pin"));
    dlg.findChild<QPushButton*>(QStringLiteral("pairJoin"))->click();
    pinShown("pair-dialog-join", dlg);
  }
  {
    PairDialog::Hooks h;
    h.state = [] { return stateOf(QStringLiteral("idle")); };
    h.advanced.stun = [] { return QStringLiteral("stun:stun.example.org:3478"); };
    h.advanced.turn = [] {
      return stencil::net::pair::TurnServer{QStringLiteral("turn:turn.example.org:3478"), QStringLiteral("ann"), QStringLiteral("pin")};
    };
    PairDialog dlg(h, ROWS);
    dlg.findChild<QTabWidget*>(QStringLiteral("pairTabs"))->setCurrentIndex(2);
    pinShown("pair-dialog-advanced", dlg);
  }
}
