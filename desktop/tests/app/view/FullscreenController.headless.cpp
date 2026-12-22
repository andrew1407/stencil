// Headless check of app/view/FullscreenController.hpp — the arithmetic fullscreen mode runs
// once the window chrome is out of the way: which edge band counts as a hover reveal
// (and the hysteresis that stops the revealed rows flickering shut under the cursor),
// and the viewport ratio a fullscreen switch hands the canvas so the change of mode
// reads as one zoom. Pure geometry; no widgets, no display.
#include "FullscreenController.hpp"

#include <QCoreApplication>
#include <cmath>

#include "../../support/check.hpp"

using stencil::gui::FullscreenController;

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  const QSize win(1200, 800);

  // ── Defaults: with nothing captured yet, an exit restores the chrome as shown.
  {
    FullscreenController fs;
    check(fs.wasToolbars && fs.wasPanel, "with nothing captured yet, exit restores both");
  }

  // ── Keep-zones: measured from the revealed widget, with a floor.
  check(FullscreenController::toolbarKeepBand(0) == 150, "an unmeasurable row falls back to 150px");
  check(FullscreenController::toolbarKeepBand(200) == 224, "tall rows keep 24px of grace below them");
  check(FullscreenController::toolbarKeepBand(100) == 150, "the floor wins over a short row");
  check(FullscreenController::panelKeepBand(1200, 0) == 400, "a hidden panel keeps a third of the window");
  check(FullscreenController::panelKeepBand(1200, 405) == 545, "a wide panel keeps its width + 140px");

  // ── Toolbars, while hidden: only the reveal band opens them.
  {
    FullscreenController fs;
    const int inBand = FullscreenController::REVEAL_TOP + FullscreenController::TOP_REVEAL_PX / 2;
    check(fs.wantBars(QPoint(600, inBand), 0), "the cursor in the top band reveals the rows");
    check(!fs.wantBars(QPoint(600, FullscreenController::REVEAL_TOP + FullscreenController::TOP_REVEAL_PX), 0),
          "past the band, the rows stay away");
    check(fs.wantBars(QPoint(600, 4), 0, false, INT_MIN, INT_MAX, 0), "the in-window kind's band starts at the edge");
    check(!fs.wantBars(QPoint(600, 100), 0, false, INT_MIN, INT_MAX, 300), "over a chat pinned on top, nothing reveals");
    check(fs.wantBars(QPoint(600, 305), 0, false, INT_MIN, INT_MAX, 300), "the band starts at the chat's foot");
    check(!fs.wantBars(QPoint(600, 400), 0), "mid-canvas never reveals the rows");
#ifdef Q_OS_MACOS
    check(!fs.wantBars(QPoint(600, 4), 0), "macOS leaves the system menu bar's strip alone");
#else
    check(fs.wantBars(QPoint(600, 0), 0), "elsewhere the whole top edge is ours");
#endif
    // The panel's tab row is in the band: a cursor over the revealed panel never starts the rows.
    check(!fs.wantBars(QPoint(1100, inBand), 0, true), "over the panel, the band does not reveal the rows");
    fs.barsShown = true;
    check(fs.wantBars(QPoint(1100, inBand), 0, true), "rows already shown stay by their keep-zone alone");
    // Below a pinned top chat, rows not laid out yet (bottom 0) keep a pointer at the chat's foot (user report: flapping).
    check(fs.wantBars(QPoint(600, 324), 0, false, INT_MIN, INT_MAX, 320), "the keep zone starts at the chat's foot");
    check(!fs.wantBars(QPoint(600, 320 + 150), 0, false, INT_MIN, INT_MAX, 320), "and ends 150px below it");
  }

  // ── Toolbars, once shown: the wider keep-zone holds them, which is the anti-flicker
  // rule — a cursor still ON the revealed rows must not close them.
  {
    FullscreenController fs;
    fs.barsShown = true;
    check(fs.wantBars(QPoint(600, 190), 200), "the cursor on a 200px-tall row set keeps them open");
    check(!fs.wantBars(QPoint(600, 300), 200), "clear of the rows and their grace, they close");
    check(fs.wantBars(QPoint(600, 140), 0), "unmeasurable rows still keep the 150px floor");
    // The zone a shown set keeps is never narrower than the band that opened it.
    check(fs.wantBars(QPoint(600, FullscreenController::REVEAL_TOP + FullscreenController::TOP_REVEAL_PX - 1), 0),
          "anything inside the reveal band also keeps them open");
  }

  // ── The panel: a generous strip opens it, then the splitter-drag allowance holds it.
  {
    FullscreenController fs;
    check(fs.wantPanel(QPoint(1195, 400), win, 0), "the right edge's 10px band reveals the panel");
    check(!fs.wantPanel(QPoint(1185, 400), win, 0), "15px in is already too far from the edge");
    check(!fs.wantPanel(QPoint(1000, 400), win, 0, 860, true), "a chat beside the panel never reveals it");
    fs.panelShown = true;
    check(fs.wantPanel(QPoint(700, 400), win, 405), "dragging the splitter inward keeps it open");
    check(!fs.wantPanel(QPoint(600, 400), win, 405), "past its width + grace, it hides again");
    check(fs.wantPanel(QPoint(900, 400), win, 0), "a third of the window is the narrow-panel floor");
    check(!fs.wantPanel(QPoint(1000, 400), win, 405, 860), "past the panel's own edge, onto the chat, it would hide");
    check(fs.wantPanel(QPoint(1000, 400), win, 405, 860, true), "…but the pointer on the chat beside it holds it");
  }

  // ── An unpinned chat: with the rows on top, with the panel on the right, alone at the left and bottom.
  {
    using stencil::gui::FsChat;
    FsChat c;
    c.pinned = false;
    c.side = FsChat::Side::TOP;
    check(FullscreenController::wantChat(QPoint(600, 4), win, c, true, false), "on top it comes with the rows");
    check(!FullscreenController::wantChat(QPoint(600, 4), win, c, false, true), "and goes with them");
    c.side = FsChat::Side::RIGHT;
    check(FullscreenController::wantChat(QPoint(1195, 400), win, c, false, true), "on the right, with the panel");
    c.side = FsChat::Side::LEFT;
    check(FullscreenController::wantChat(QPoint(5, 400), win, c, false, false), "the left edge's band brings it");
    check(!FullscreenController::wantChat(QPoint(40, 400), win, c, false, false), "40px in does not");
    c.shown = true;
    c.rect = QRect(0, 0, 340, 800);
    check(FullscreenController::wantChat(QPoint(300, 400), win, c, false, false), "shown, the pointer on it keeps it");
    check(!FullscreenController::wantChat(QPoint(400, 400), win, c, false, false), "off it, it goes");
    c.side = FsChat::Side::BOTTOM;
    c.shown = false;
    check(FullscreenController::wantChat(QPoint(600, 795), win, c, false, false), "the bottom edge's band brings it");
  }

  // ── A cursor outside the window is not a "left the zone" verdict.
  check(FullscreenController::cursorInside(QPoint(0, 0), win), "the top-left corner is inside");
  check(FullscreenController::cursorInside(QPoint(1200, 800), win), "so is the bottom-right corner");
  check(!FullscreenController::cursorInside(QPoint(-1, 400), win), "a pixel left of the window is out");
  check(!FullscreenController::cursorInside(QPoint(600, 801), win), "and so is one below it");

  // ── The zoom hand-off ratio: entering shrinks the viewport ratio below 1, leaving
  // pushes it above, and anything degenerate or invisible declines the animation.
  {
    const auto enter = FullscreenController::handoffRatio(QSize(800, 600), QSize(1600, 1200));
    check(enter.has_value() && std::abs(*enter - 0.5) < 1e-9,
          "entering fullscreen starts the canvas at half scale");
    const auto leave = FullscreenController::handoffRatio(QSize(1600, 1200), QSize(800, 600));
    check(leave.has_value() && std::abs(*leave - 2.0) < 1e-9, "leaving starts it at double");
    // The smaller axis wins, so the canvas always fits the box it appears to come from.
    const auto skew = FullscreenController::handoffRatio(QSize(800, 1200), QSize(1600, 1200));
    check(skew.has_value() && std::abs(*skew - 0.5) < 1e-9, "the tighter axis sets the ratio");
    check(!FullscreenController::handoffRatio(QSize(1000, 1000), QSize(1000, 1000)),
          "an unchanged viewport is not worth animating");
    check(!FullscreenController::handoffRatio(QSize(1000, 1000), QSize(1005, 1005)),
          "a sub-1% change is below the visible threshold");
    check(!FullscreenController::handoffRatio(QSize(10, 10), QSize(1000, 1000)),
          "an absurd shrink is refused rather than played");
    check(!FullscreenController::handoffRatio(QSize(1000, 1000), QSize(10, 10)),
          "…and so is an absurd growth");
    check(!FullscreenController::handoffRatio(QSize(), QSize(800, 600)),
          "nothing captured means nothing to animate");
    check(!FullscreenController::handoffRatio(QSize(800, 600), QSize(0, 0)),
          "a collapsed viewport never divides by zero");
  }

  {  // The platform's late echoes of the app's own asks, against the system's own switch.
    FullscreenController fs;
    fs.noteAsk(true);
    fs.noteAsk(false);
    check(fs.takeEcho(true) && fs.takeEcho(false) && fs.asked.empty(), "a quick in and out echoes as ours, in order");
    check(!fs.takeEcho(true), "with no ask out, the screen taken is the system's");
    fs.noteAsk(true);
    fs.noteAsk(false);
    fs.noteAsk(true);
    check(fs.takeEcho(false) && fs.asked.size() == 1, "an echo the platform folded away is passed over");
    fs.noteAsk(false);
    check(fs.takeEcho(false) && fs.asked.empty(), "the last ask's echo empties the queue");
    fs.noteAsk(true);
    check(!fs.takeEcho(false) && fs.asked.empty(), "a word no ask matches voids every ask");
    for (int i = 0; i < 20; ++i) fs.noteAsk(i % 2 == 0);
    check(fs.asked.size() == FullscreenController::ASK_CAP, "asks whose echoes never come stay capped");
  }

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
