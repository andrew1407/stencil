#pragma once
// Shared ground for the look-sync suites (tests/app/theme/MainWindow.look*.gui.cpp): two windows opened alike, every look
// field moved off its default, and what a window's own code reads of the look it wears.
#include "MainWindowSkin.gui.hpp"
#include "SettingsDialog.hpp"
#include "lookFields.hpp"
#include "skinPrefs.hpp"
#include "toolbarLayout.hpp"
#include "../src/support/console/consolePace.hpp"
#include "../src/support/look/LookRooms.hpp"
#include "../src/support/skin/skinAppliers.hpp"

#include <functional>
#include <memory>

namespace support = stencil::support;
using stencil::gui::Settings;

namespace stencil::guitest {
  // A window's look as its own event would read it: the store the painters ask, not only its settings.
  struct Read {
    support::MotionMode motion;
    support::DrawingStyle drawing;
    double speed, consoleSpeed;
    bool multiWindow, hoverPreview;
    support::Skin skin;
    QColor window;
  };
  inline Read readIn(QWidget* w) {
    class Probe : public QObject {
     public:
      using QObject::QObject;
      std::function<void()> run;
      bool event(QEvent* e) override { if (e->type() == QEvent::User) run(); return QObject::event(e); }
    } probe(w);
    Read out{};
    probe.run = [&] {
      out = {support::motionMode(), support::drawingStyle(), support::motionSpeed(), support::consoleSpeed(),
             support::multiWindow(), support::hoverPreview(), support::skin(), support::lookPalette().color(QPalette::Window)};
    };
    QEvent e(QEvent::User);
    QCoreApplication::sendEvent(&probe, &e);
    return out;
  }
  inline bool operator==(const Read& a, const Read& b) {
    return a.motion == b.motion && a.drawing == b.drawing && a.speed == b.speed && a.consoleSpeed == b.consoleSpeed &&
           a.multiWindow == b.multiWindow && a.hoverPreview == b.hoverPreview && a.skin == b.skin && a.window == b.window;
  }
  inline Settings plain() {
    Settings s;
    s.themeMode = QStringLiteral("light");
    return s;
  }
  // Every look field away from its default.
  inline Settings dressed(Settings s) {
    s.themeMode = QStringLiteral("dark");
    s.accentColor = QStringLiteral("pink");
    support::ToolbarLayout menu = support::defaultToolbarLayout();
    s.toolbarLayout = support::toolbarLayoutJson(support::moveToolbarSection(menu, menu.sections.first().id, 2));
    s.fsEdgeReveal = false;
    s.motionMode = QStringLiteral("water");
    s.drawingAnimations = QStringLiteral("neon");
    s.motionSpeed = 0.8;
    s.consoleSpeed = 0.9;
    s.multiWindow = true;
    s.hoverPreview = false;
    s.defaultColor = QStringLiteral("#112233");
    s.defaultPointColor = QStringLiteral("#223344");
    s.defaultThickness = 9;
    s.defaultPointSize = 11;
    s.defaultStyle = QStringLiteral("dashed");
    s.defaultFillColor = QStringLiteral("#334455");
    s.selGlowColor = QStringLiteral("#445566");
    s.hoverRingColor = QStringLiteral("#556677");
    s.focusRingColor = QStringLiteral("#667788");
    s.holdDrawDelay = 900;
    return s;
  }
  // What a sheet-less child of `w` paints its ground with.
  inline QColor groundOf(const QWidget& w) { return w.palette().color(QPalette::Window); }
  inline void dropSkin() {
    for (const auto apply : {&support::applyWebcoreLook, &support::applyAquaLook, &support::applyRetrowaveLook, &support::applyViceLook,
                             &support::applyDestinyLook, &support::applyCreedLook, &support::applyPlayStencilLook, &support::applyFeelStencilLook})
      apply(false);
    support::setSkin(support::Skin::DEFAULT);
    support::clearMotionOverride();
    support::skinRestored() = false;
    stencil::gui::fileStore::saveSkin({});
  }
}  // namespace stencil::guitest
