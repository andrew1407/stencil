// A tick arrives with its animation (support/control/swap/checkHold.hpp): the box shows its empty state while the
// particles or the neon are up, and the tick once they land.
#include "controlSwapParts.hpp"
#include "checkNeon.hpp"

namespace {
  void arrivesWith(QDialog& host, QCheckBox* box, const char* overlay, const char* what) {
    const auto live = [&host, overlay] { return !host.findChildren<QWidget*>(QString::fromLatin1(overlay)).isEmpty(); };
    const auto shot = [box] { return box->grab(stencil::gui::ctl::indicatorRect(box)).toImage(); };
    box->setChecked(false);
    check(pumpUntil([&live] { return !live(); }, 4000), what);
    const QImage empty = shot();
    box->setChecked(true);
    check(live() && shot() == empty, "…the box is still empty the moment its tick sets out");
    pumpFor(60);
    check(!live() || shot() == empty, "…and while it is on its way");
    check(pumpUntil([&live] { return !live(); }, 4000) && shot() != empty, "…ticked once it lands");
    box->setChecked(false);
    check(shot() == empty, "an untick empties the box at once: the old tick leaves over it");
    check(pumpUntil([&live] { return !live(); }, 4000) && shot() == empty, "…and stays empty");
    box->setChecked(true);
    box->setChecked(false);
    box->setChecked(true);
    check(pumpUntil([&live] { return !live(); }, 4000) && shot() != empty, "a burst ends on the tick it asked for");
    const QImage ticked = shot();
    pumpFor(60);
    check(shot() == ticked, "…and rests there");
    box->setChecked(false);
    pumpUntil([&live] { return !live(); }, 4000);
  }
}  // namespace

void tickArrivesWithItsAnimation(QDialog& host, QCheckBox* box) {
  std::printf("the tick arrives with its animation:\n");
  arrivesWith(host, box, CHECK_SWAP_OBJECT_NAME, "particles");
  const auto was = stencil::support::motionMode();
  stencil::support::setMotionMode(stencil::support::MotionMode::NEON);
  arrivesWith(host, box, stencil::gui::CHECK_NEON_OBJECT_NAME, "neon");
  stencil::support::setMotionMode(was);
}
