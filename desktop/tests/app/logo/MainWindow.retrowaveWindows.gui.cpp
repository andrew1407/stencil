// MainWindow GUI e2e — The retrowave skin's windows: a control scrolled out of the settings list lights nothing over the
// footer, and a popover and a side-by-side window wear their light.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/frames.hpp"

#include <QApplication>
#include <QDialog>
#include <QPushButton>
#include <QScopeGuard>
#include <QTimer>

#include <functional>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The `cls` window `act` opens over `win`, handed to `look` once its reveal has run, then closed.
  static void withDialog(MainWindow& win, QAction* act, const char* cls, std::function<void(QWidget*)> look) {
    QTimer::singleShot(900, &win, [look, cls] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top->isVisible() && top->inherits(cls)) {
          look(top);
          static_cast<QDialog*>(top)->reject();
        }
    });
    act->trigger();
  }
  static void withSettings(MainWindow& win, std::function<void(QWidget*)> look) {
    withDialog(win, win.acts.settings, "stencil::gui::SettingsDialog", std::move(look));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isRetrowave()) { support::setSkin(support::Skin::DEFAULT); support::applyRetrowaveLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  // A control scrolled out of the settings list lights nothing: its tile and glow once showed through the footer.
  void scrolledOutControlsLightNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("retrowave"));
    QTRY_VERIFY(support::isRetrowave());
    bool looked = false;
    withSettings(win, [&looked](QWidget* top) {
      QPushButton* reset = nullptr;
      for (QPushButton* b : top->findChildren<QPushButton*>())
        if (b->text() == QStringLiteral("Reset All")) reset = b;
      QVERIFY(reset);
      const QImage shot = top->grab().toImage();
      const QPoint at = reset->mapTo(top, QPoint(0, reset->height() / 2)) - QPoint(40, 0);
      const QPoint ground = QPoint(at.x(), reset->mapTo(top, QPoint(0, 0)).y() - 6);
      const double dpr = shot.devicePixelRatio();
      const QColor a = shot.pixelColor(at * dpr), b = shot.pixelColor(ground * dpr);
      const int diff = qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
      QVERIFY2(diff < 24, qPrintable(QStringLiteral("footer beside Reset All %1 vs its ground %2").arg(a.name(), b.name())));
      looked = true;
    });
    QVERIFY(looked);
    type(win, QStringLiteral("retrowave"));
  }

  // A popover and a side-by-side window have no backdrop to light them: each wears its own halo, lit past its edge.
  void popoverAndSideBySideWindowWearTheirLight() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("retrowave"));
    QTRY_VERIFY(support::isRetrowave());
    const auto lit = [](QWidget* halo, QWidget* box) {
      const QImage img = halo->grab().toImage();
      const double dpr = img.devicePixelRatio();
      return img.pixelColor((QPointF(halo->width() / 2.0, (halo->height() - box->height()) / 2.0 - 4) * dpr).toPoint()).alpha() > 0;
    };
    for (auto it = win.parts.popover.state.buttons.cbegin(); it != win.parts.popover.state.buttons.cend(); ++it)
      if (it.value() == win.acts.projects) win.parts.popover.state.anchor = static_cast<QWidget*>(it.key());
    QVERIFY(win.parts.popover.state.anchor);
    bool popLit = false;
    QTimer::singleShot(900, &win, [&] {
      QWidget* overlay = win.findChild<QWidget*>(QStringLiteral("popoverOverlay"));
      QWidget* halo = win.findChild<QWidget*>(QStringLiteral("popoverHalo"));
      popLit = overlay && halo && halo->isVisible() && lit(halo, overlay);
      if (win.parts.popover.state.active) win.parts.popover.state.active->reject();
    });
    win.acts.projects->trigger();
    QVERIFY2(popLit, "the projects popover has no light round it");
    QTRY_VERIFY(win.findChildren<QWidget*>(QStringLiteral("popoverHalo")).isEmpty());
    support::setMultiWindow(true);
    const auto single = qScopeGuard([] { support::setMultiWindow(false); });
    bool winLit = false;
    withDialog(win, win.acts.projects, "stencil::gui::ProjectsDialog", [&](QWidget* top) {
      QWidget* halo = top->findChild<QWidget*>(QStringLiteral("windowHalo"), Qt::FindDirectChildrenOnly);
      winLit = halo && halo->isVisible() && halo->isWindow() && lit(halo, top);
    });
    QTRY_VERIFY2(winLit, "the side-by-side projects window has no light round it");
    type(win, QStringLiteral("retrowave"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.retrowaveWindows.gui.moc"
