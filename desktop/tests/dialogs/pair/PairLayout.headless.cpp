// The Pairing window's Host page as it stands and moves, under the app stylesheet with motion ON: a hairline
// over each section, the two checks plain under keyboard focus, the window kept still when the roll call of
// other windows answers, and a fold opening and closing without moving anything above it.
// Browser twin: css/components/pair/pair.css .pair-section-row, .pair-follow.
#include "FoldSection.hpp"
#include "PairWindowsSection.hpp"
#include "motionPrefs.hpp"
#include "pairFakes.hpp"
#include "theme.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QKeyEvent>
#include <QTabWidget>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

namespace {

  constexpr int RULE_REACH_PX = 48;   // a section's hairline stands this near above its header
  constexpr int DRIFT_PX = 3;         // a layout pass caught inside one frame; a jump is several times this
  constexpr int ROLL_CALL_MS = 250;   // the other windows answer after the window is up
  constexpr int SETTLE_MS = 900;      // a slide or a roll call has landed
  constexpr int FOCUS_MS = 500;

  int yIn(const QWidget* w, const QWidget* dlg) { return w->mapTo(dlg, QPoint()).y(); }

  // A hairline stands within RULE_REACH_PX above the fold head named `head`.
  bool isRuledAbove(QWidget* dlg, const char* head) {
    const int at = yIn(find<QWidget>(dlg, head), dlg);
    for (const QWidget* line : dlg->findChildren<QWidget*>(QStringLiteral("modalDivider"))) {
      const int y = yIn(line, dlg);
      if (line->isVisible() && y < at && at - y <= RULE_REACH_PX) return true;
    }
    return false;
  }

  QRgb edgeInk(QCheckBox* box) {
    const QImage shot = box->grab().toImage();
    return shot.pixel(shot.width() - 3, shot.height() / 2);
  }

}  // namespace

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");   // the fold's frames are the subject
  QApplication app(argc, argv);
  app.setStyleSheet(buildStylesheet(true));
  const auto pumpFor = [](int ms) { pumpUntil([] { return false; }, ms); };

  PairDialog::State hosting{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
  hosting.peers = {{QStringLiteral("Ann"), QStringLiteral("123456"), 3, QStringLiteral("view")}};
  int shownH = -1;
  PairDialog::Hooks h;
  h.state = [&hosting] { return hosting; };
  PairDialog* dlgRef = nullptr;
  h.windows.discover = [&](std::function<void(const QList<PairWindowsSection::Window>&)> done) {
    QTimer::singleShot(ROLL_CALL_MS, qApp, [&, done] {
      if (dlgRef) shownH = dlgRef->height();
      done({{QStringLiteral("abcdefghij"), QStringLiteral("Window with no project")}});
    });
  };
  h.windows.invite = [](const QString&, const QString&, PairWindowsSection::Done) {};
  PairDialog dlg(h, {{QStringLiteral("p1"), QStringLiteral("One"), true}, {QStringLiteral("p2"), QStringLiteral("Two")}});
  dlgRef = &dlg;
  dlg.show();
  dlg.refresh();
  pumpFor(SETTLE_MS);
  check(shownH > 0 && shownH == dlg.height(), "the roll call's answer moves no window: Other Stencil windows stood from the first frame");
  check(isRuledAbove(&dlg, "pairGuestHead") && isRuledAbove(&dlg, "pairShareHead") && isRuledAbove(&dlg, "pairWindowsHead"),
        "a hairline stands over Connected guests, Projects to share and Other Stencil windows (browser .pair-section-row)");

  auto* follow = find<QCheckBox>(&dlg, "pairFollow");
  auto* chat = find<QCheckBox>(&dlg, "pairChatShare");
  dlg.activateWindow();
  follow->setFocus(Qt::TabFocusReason);
  pumpUntil([follow] { return follow->hasFocus(); }, FOCUS_MS);
  const QRgb plain = edgeInk(chat);
  chat->setFocus(Qt::TabFocusReason);
  check(pumpUntil([chat] { return chat->hasFocus(); }, FOCUS_MS) && edgeInk(chat) == plain,
        "Share the assistant chat stays plain under keyboard focus: no wash behind its row");

  if (stencil::support::motionReduced()) {
    std::printf("SKIPPED the fold's frames: motion is off\n");
  } else {
    auto* tabs = find<QTabWidget>(&dlg, "pairTabs");
    QWidget* head = find<QWidget>(&dlg, "pairShareHead");
    const int tabsY = yIn(tabs, &dlg), headY = yIn(head, &dlg), closedH = dlg.height();
    int drift = 0, grownH = 0;
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, &dlg, [&] {
      drift = std::max({drift, std::abs(yIn(tabs, &dlg) - tabsY), std::abs(yIn(head, &dlg) - headY)});
      grownH = std::max(grownH, dlg.height());
    });
    watch.start(1);
    for (int round = 0; round < 2; round++) {
      QKeyEvent space(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
      QApplication::sendEvent(head, &space);
      pumpFor(SETTLE_MS);
    }
    watch.stop();
    check(grownH > closedH && dlg.height() == closedH, "Projects to share opens the window taller and closes it back");
    check(drift <= DRIFT_PX, "…while the tabs and the fold's own header stay put on every frame, opening and closing (user report)");
  }
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
