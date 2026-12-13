// MainWindow GUI e2e — the Visual settings' resets under a skin (support/skin/skinDefaults.hpp): a row's
// double-click, Reset All and the logo's accent cycle return to the look the skin's word sets — webcore still, no line drawing, Gray;
// aqua Sliding, Blue — and to the app's own without one. Browser twin: tests/ui/skinDefaults.test.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/control/dblReset.hpp"

#include <QCheckBox>
#include <QSpinBox>
#include <QWheelEvent>
#include <QPushButton>
#include <QListView>
#include "../../../src/support/menu/SearchCombo.hpp"
#include "../../../src/support/aqua/AquaCheckDelegate.hpp"

namespace sup = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The reset defaults the window's rows carry, by what they hold.
  static QStringList resetDefaults(QWidget* dlg) {
    QStringList out;
    for (QWidget* c : dlg->findChildren<QWidget*>()) {
      const QVariant v = c->property(sup::RESET_DEFAULT_PROPERTY);
      if (v.isValid()) out << v.toString();
    }
    return out;
  }

 private slots:
  // A number field steps on the wheel only once focused, as the browser's do: scrolling the window over the
  // hold-to-draw delay walked it 50 ms a notch (support/modal/modalChromePrompt.cpp insetModalSpinText).
  void aSpinBoxIgnoresTheWheelUntilFocused() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::SettingsDialog dlg(win.settings, &win);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QSpinBox* hold = nullptr;
    for (QSpinBox* spin : dlg.findChildren<QSpinBox*>()) if (spin->maximum() == 3000 && spin->minimum() == 100) hold = spin;
    QVERIFY(hold);
    const int was = hold->value();
    const auto wheel = [&] {
      const QPointF at(hold->rect().center());
      QWheelEvent e(at, hold->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
      QCoreApplication::sendEvent(hold, &e);
    };
    dlg.setFocus();
    wheel();
    QCOMPARE(hold->value(), was);   // passing over it, the window scrolls instead
    hold->setFocus();
    QTRY_VERIFY(hold->hasFocus());
    wheel();
    QVERIFY(hold->value() != was);   // clicked into, it steps
  }
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { sup::setSkin(sup::Skin::DEFAULT); }

  void theResetsReturnToTheSkinsLook() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    const struct { sup::Skin skin; QString mode; QString drawing; QString accent; QString theme; } cases[] = {
        {sup::Skin::DEFAULT, QStringLiteral("particles"), QStringLiteral("particles"), QStringLiteral("violet"), QStringLiteral("system")},
        {sup::Skin::WEBCORE, QStringLiteral("none"), QStringLiteral("none"), QStringLiteral("grey"), QStringLiteral("light")},
        {sup::Skin::AQUA, QStringLiteral("slide"), QStringLiteral("transition"), QStringLiteral("blue"), sup::skinDefaults(sup::Skin::AQUA).theme},
    };
    for (const auto& c : cases) {
      sup::setSkin(c.skin);
      stencil::gui::Settings odd = win.settings;
      odd.motionMode = QStringLiteral("water");
      odd.drawingAnimations = c.drawing == QLatin1String("neon") ? QStringLiteral("none") : QStringLiteral("neon");
      odd.accentColor = QStringLiteral("teal");
      odd.themeMode = c.theme == QLatin1String("dark") ? QStringLiteral("light") : QStringLiteral("dark");
      stencil::gui::SettingsDialog dlg(odd, &win);
      QCOMPARE(dlg.findChild<QComboBox*>("motionModeCombo")->property(sup::RESET_DEFAULT_PROPERTY).toString(), c.mode);
      QVERIFY2(resetDefaults(&dlg).contains(c.accent), qPrintable("the accent row's double-click: " + c.accent));

      QPushButton* resetAll = nullptr;
      for (QPushButton* b : dlg.findChildren<QPushButton*>()) if (b->text() == QLatin1String("Reset All")) resetAll = b;
      QVERIFY(resetAll);
      dismissModal(QStringLiteral("Reset"));
      resetAll->click();
      const stencil::gui::Settings out = dlg.result();
      QCOMPARE(out.motionMode, c.mode);
      QCOMPARE(out.drawingAnimations, c.drawing);
      QCOMPARE(out.accentColor, c.accent);
      QCOMPARE(out.themeMode, c.theme);
    }
  }

  // Appearance counts: Light or Dark is off the default System, so Reset All wakes for it alone (user report).
  void aLightOrDarkAppearanceWakesResetAll() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    sup::setSkin(sup::Skin::DEFAULT);
    for (const QString& mode : {QStringLiteral("system"), QStringLiteral("light"), QStringLiteral("dark")}) {
      stencil::gui::Settings s;   // every visual at its default…
      s.themeMode = mode;         // …but the appearance
      stencil::gui::SettingsDialog dlg(s, &win);
      QPushButton* resetAll = nullptr;
      for (QPushButton* b : dlg.findChildren<QPushButton*>()) if (b->text() == QLatin1String("Reset All")) resetAll = b;
      QVERIFY(resetAll);
      QVERIFY2(resetAll->isEnabled() == (mode != QLatin1String("system")), qPrintable("appearance " + mode));
    }
  }

  // The logo's accent cycle: a custom colour steps to the skin's default, not the app's.
  void aCustomAccentCyclesToTheSkinsDefault() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    for (const auto& [skin, accent] : {std::pair{sup::Skin::DEFAULT, QStringLiteral("violet")},
                                       std::pair{sup::Skin::WEBCORE, QStringLiteral("grey")},
                                       std::pair{sup::Skin::AQUA, QStringLiteral("blue")}}) {
      sup::setSkin(skin);
      win.settings.accentColor = QStringLiteral("#123456");
      win.parts.theme.cycleAccentPreset();
      QCOMPARE(win.settings.accentColor, accent);
    }
  }

  // Main theme previews as the logo's popover does: resting on a row shows that colour app-wide, closing the list
  // ends it (browser ui/accent/picker.js preview).
  void restingOnAMainThemeRowPreviewsIt() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::SettingsDialog dlg(win.settings, &win);
    QStringList shown;
    dlg.setAccentPreview([&](const QString& key) { shown << key; });
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    stencil::gui::SearchComboBox* accent = nullptr;
    for (QComboBox* c : dlg.findChildren<QComboBox*>())
      if (c->property(sup::SWATCH_ROWS_PROPERTY).toBool()) accent = static_cast<stencil::gui::SearchComboBox*>(c);
    QVERIFY(accent);
    accent->showPopup();
    QTRY_VERIFY(accent->popupList() && accent->popupList()->isVisible());
    QListView* rows = accent->popupList();
    const int orange = accent->findData(QStringLiteral("orange"));
    QVERIFY(orange >= 0 && accent->currentIndex() != orange);
    emit rows->entered(rows->model()->index(orange, 0));
    QTRY_COMPARE(shown, QStringList{QStringLiteral("orange")});
    accent->hidePopup();
    QTRY_COMPARE(shown, (QStringList{QStringLiteral("orange"), QString()}));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinDefaults.gui.moc"
