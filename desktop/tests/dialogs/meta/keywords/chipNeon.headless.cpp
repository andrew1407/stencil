// Neon's keyword chip (dialogs/meta/keywords/chipNeon) against the browser's meta.css kwChipNeonIn / kwChipNeonLeave:
// the keyframes' opacity, glow and rim, the leave's held then eased fold, the light's colour per skin, the halo outside
// the pill only, and a play that ends shown (in) or hidden (out) with its overlay and the word's filter gone.
#include "chipNeon.hpp"
#include "../../../../src/support/skinPrefs.hpp"
#include "../../../../src/support/retrowave/tokens.hpp"
#include "../../../../src/support/skin/skinAppliers.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <cmath>
#include <cstdio>

#include "../../../support/check.hpp"

using namespace stencil::gui;

namespace {
  bool same(double a, double b) { return std::abs(a - b) < 1e-6; }

  void pumpFor(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 5);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  }

  void keyframes() {
    check(same(chipNeonAt(true, 0).opacity, 0) && same(chipNeonAt(true, 0).glow, 0) && same(chipNeonAt(true, 0).rim, 1),
          "in: hidden, unlit, its rim already the neon");
    check(same(chipNeonAt(true, 0.15).opacity, 0.5) && same(chipNeonAt(true, 0.3).opacity, 1)
              && same(chipNeonAt(true, 0.3).glow, 1), "in: shown and fully lit by 30%");
    check(same(chipNeonAt(true, 0.5).glow, 1) && same(chipNeonAt(true, 0.65).glow, 1)
              && same(chipNeonAt(true, 0.825).glow, 0.5), "in: the glow holds to 65%, then fades");
    check(same(chipNeonAt(true, 1).opacity, 1) && same(chipNeonAt(true, 1).glow, 0) && same(chipNeonAt(true, 1).rim, 0),
          "in: at rest in its own look");
    check(same(chipNeonAt(false, 0).opacity, 1) && same(chipNeonAt(false, 0).glow, 1), "leave: from lit");
    check(same(chipNeonAt(false, 0.08).opacity, 0.2) && same(chipNeonAt(false, 0.16).opacity, 0.95)
              && same(chipNeonAt(false, 0.24).opacity, 0.15) && same(chipNeonAt(false, 0.32).opacity, 0.7)
              && same(chipNeonAt(false, 0.4).opacity, 0.1), "leave: flickers like a dying tube");
    check(same(chipNeonAt(false, 0.48).opacity, 0) && same(chipNeonAt(false, 0.48).glow, 0)
              && same(chipNeonAt(false, 0.24).glow, 0.5) && same(chipNeonAt(false, 1).opacity, 0),
          "leave: out and unlit by 48%");
    check(same(chipNeonFold(0.3), 1) && same(chipNeonFold(CHIP_NEON_LEAVE_HOLD), 1) && same(chipNeonFold(1), 0),
          "fold: the slot held through the blink, gone at the end");
    check(chipNeonFold(0.74) < 0.2, "fold: cubic-bezier(0.2, 0.8, 0.2, 1) sheds most of the width early");
  }

  void colours() {
    using namespace stencil::support;
    const QColor accent("#7c3aed");
    setSkin(Skin::DEFAULT);
    check(chipNeonColor(accent) == accent, "the light is the accent");
    setSkin(Skin::RETROWAVE);
    applyRetrowaveLook(true);   // as the app installs a skin: its prefs and its look
    setSkinDark(true);
    check(chipNeonColor(accent) == retrowaveTokens(accent, true).a, "…retrowave's tube (--rw-a) under its skin");
    applyRetrowaveLook(false);
    setSkin(Skin::DEFAULT);
  }

  void halo() {
    QImage img(200, 120, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const QRectF box(50, 47, 100, 26);
    {
      QPainter p(&img);
      paintChipNeonHalo(p, box, QColor("#00e5ff"), ChipNeonFrame{1.0, 1.0, 0.0});
    }
    check(qAlpha(img.pixel(100, 60)) == 0, "halo: nothing over the chip's own face");
    check(qAlpha(img.pixel(100, 46)) > 200, "halo: the 1.5px ring burns just past the edge");
    check(qAlpha(img.pixel(100, 30)) > 0 && qAlpha(img.pixel(100, 30)) < qAlpha(img.pixel(100, 40)),
          "halo: the blur reaches out and falls off");
    QImage off(200, 120, QImage::Format_ARGB32_Premultiplied);
    off.fill(Qt::transparent);
    {
      QPainter p(&off);
      paintChipNeonHalo(p, box, QColor("#00e5ff"), ChipNeonFrame{1.0, 0.0, 0.0});
    }
    check(qAlpha(off.pixel(100, 46)) == 0, "halo: unlit draws nothing");
  }

  void play(bool in) {
    QWidget host;
    host.resize(300, 120);
    auto* chip = new QFrame(&host);
    auto* row = new QHBoxLayout(chip);
    row->addWidget(new QLabel(QStringLiteral("kitchen"), chip));
    chip->setGeometry(60, 47, 100, 26);
    host.show();
    auto* veil = new QGraphicsOpacityEffect(chip);
    chip->setGraphicsEffect(veil);
    bool landed = false;
    check(playChipNeon(&host, chip, veil, in, 120, [&landed] { landed = true; }), in ? "in: plays" : "leave: plays");
    check(host.findChild<QWidget*>("chipNeonGlow") != nullptr, "…over the row, in its host");
    pumpFor(600);
    check(landed, "…and says when the light is out");
    check(same(veil->opacity(), in ? 1.0 : 0.0), in ? "in: ends fully shown" : "leave: ends hidden");
    check(host.findChild<QWidget*>("chipNeonGlow") == nullptr, "…its overlay gone");
    check(!playChipNeon(&host, nullptr, veil, in, 120), "nothing to light, nothing played");
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  keyframes();
  colours();
  halo();
  play(true);
  play(false);
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
