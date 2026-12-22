// MainWindow GUI e2e — The theme lens's release (app/theme/lens/ThemePainterLens.cpp; browser twin
// ui/drag/themeLens.js): let go anywhere, the lens shrinks away and the theme stays, nothing wiped
// and nothing stored; back on the switch, nothing happens; a plain click still toggles. Shared
// ground is in themeLensGui.hpp.
#include "themeLensGui.hpp"
#include "ThemeLens.hpp"
#include "../../steppedFrames.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QToolButton* themeSwitch(MainWindow& win) { return switchFor(win, win.acts.theme); }
  static void storeTheme(MainWindow& win, const QString& mode) {
    Settings s = win.settings;
    s.themeMode = mode;
    win.applySettings(s, /*persist=*/true);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // With motion on: on every stepped frame the circle is the close's ease at the frame clock's time, gone on the
  // first frame past CLOSE_MS (longer than the open's), and the theme holds throughout.
  void aReleaseClosesTheLensAndTheThemeStays() {
    using stencil::gui::ThemeLens;
    const auto motion = withMotion();
    const SteppedFrames frames;
    MainWindow win(nullptr, /*restoreLast=*/false);
    CanvasWidget* canvas = openLoaded(win);
    QVERIFY(canvas->hasImage());
    QTRY_COMPARE(wipesOn(win), 0);
    QToolButton* button = themeSwitch(win);
    QVERIFY(button);
    QVERIFY(ThemeLens::CLOSE_MS > ThemeLens::GROW_MS);
    const QString mode = win.settings.themeMode;
    const QPoint spots[] = {iconCentre(canvas), iconCentre(win.tools.headerToolbar),
                            win.mapToGlobal(QPoint(-60, -60))};
    for (const QPoint& at : spots) {
      const bool dark = win.painted.dark;
      const QByteArray stored = settingsBytes();
      liftIcon(button);
      QPointer<ThemeLens> lens = static_cast<ThemeLens*>(lensOf(win));
      QVERIFY(lens);
      QTRY_COMPARE(lens->getRadius(), double(ThemeLens::RADIUS));
      iconMouse(button, QEvent::MouseMove, at);
      iconMouse(button, QEvent::MouseButtonRelease, at);   // the close starts on the release itself
      const qint64 t0 = stencil::support::FramePulse::now();
      qint64 goneAt = -1;
      QStringList off;
      const auto sampler = SteppedFrames::eachFrame([&] {
        const qint64 ms = stencil::support::FramePulse::now() - t0;
        if (win.painted.dark != dark) off << QStringLiteral("the theme moved at %1 ms").arg(ms);
        if (goneAt >= 0) return;
        if (!lens || !lens->isVisible()) { goneAt = ms; return; }
        const double want = ThemeLens::RADIUS * (1 - ThemeLens::radiusAt(ms * double(ThemeLens::GROW_MS) / ThemeLens::CLOSE_MS) / ThemeLens::RADIUS);
        if (std::abs(lens->getRadius() - want) > 1e-9 && off.size() < 5) off << QStringLiteral("%1 ms: r %2, not %3").arg(ms).arg(lens->getRadius()).arg(want);
      });
      QVERIFY2(QTest::qWaitFor([&] { return goneAt >= 0 && !lensOf(win); }, 10000), "…then the lens is gone");
      QVERIFY2(off.isEmpty(), qPrintable(off.join(QStringLiteral("; "))));
      QVERIFY2(goneAt >= ThemeLens::CLOSE_MS && goneAt < ThemeLens::CLOSE_MS + stencil::support::FramePulse::frameMs(),
               qPrintable(QStringLiteral("the circle shrank away in %1 ms").arg(goneAt)));
      QVERIFY2(win.painted.dark == dark && settingsBytes() == stored && wipesOn(win) == 0,
               "and the theme stays, nothing stored, nothing wiped");
    }
    QCOMPARE(win.settings.themeMode, mode);
  }

  void releasedBackOnTheSwitchNothingHappens() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    QToolButton* button = themeSwitch(win);
    QVERIFY(button);
    const bool dark = win.painted.dark;
    const QByteArray stored = settingsBytes();
    dragIcon(button, iconCentre(button) + QPoint(-200, 240), iconCentre(button));
    QVERIFY2(!lensOf(win) && win.painted.dark == dark && settingsBytes() == stored,
             "released back on the switch, the drag cancels and the release clicks nothing");
  }

  void aPlainClickStillToggles() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    QToolButton* button = themeSwitch(win);
    QVERIFY(button);
    const QString mode = win.settings.themeMode;
    const bool dark = win.painted.dark;
    iconMouse(button, QEvent::MouseButtonPress, iconCentre(button));
    iconMouse(button, QEvent::MouseButtonRelease, iconCentre(button));
    QCoreApplication::processEvents();
    QVERIFY2(!lensOf(win) && win.painted.dark != dark, "a click flips the theme, no lens in sight");
    storeTheme(win, mode);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeLensDrop.gui.moc"
