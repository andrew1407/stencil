// MainWindow GUI e2e — the Visual settings' resets under a skin (support/skin/skinDefaults.hpp): a row's
// double-click, Reset All and the logo's accent cycle return to the look the skin's word sets — webcore still, no line drawing, Gray;
// aqua Sliding, Blue — and to the app's own without one. Browser twin: tests/ui/skinDefaults.test.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/control/dblReset.hpp"

#include <QCheckBox>
#include <QPushButton>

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
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { sup::setSkin(sup::Skin::DEFAULT); }

  void theResetsReturnToTheSkinsLook() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    const struct { sup::Skin skin; QString mode; bool drawing; QString accent; } cases[] = {
        {sup::Skin::DEFAULT, QStringLiteral("particles"), true, QStringLiteral("violet")},
        {sup::Skin::WEBCORE, QStringLiteral("none"), false, QStringLiteral("grey")},
        {sup::Skin::AQUA, QStringLiteral("slide"), true, QStringLiteral("blue")},
    };
    for (const auto& c : cases) {
      sup::setSkin(c.skin);
      stencil::gui::Settings odd = win.settings;
      odd.motionMode = QStringLiteral("water");
      odd.drawingAnimations = !c.drawing;
      odd.accentColor = QStringLiteral("teal");
      stencil::gui::SettingsDialog dlg(odd, &win);
      QCOMPARE(dlg.findChild<QComboBox*>("motionModeCombo")->property(sup::RESET_DEFAULT_PROPERTY).toString(), c.mode);
      QVERIFY2(resetDefaults(&dlg).contains(c.accent), qPrintable("the accent row's double-click: " + c.accent));

      QPushButton* resetAll = nullptr;
      for (QPushButton* b : dlg.findChildren<QPushButton*>()) if (b->text() == QLatin1String("Reset All")) resetAll = b;
      QVERIFY(resetAll);
      resetAll->click();
      const stencil::gui::Settings out = dlg.result();
      QCOMPARE(out.motionMode, c.mode);
      QCOMPARE(out.drawingAnimations, c.drawing);
      QCOMPARE(out.accentColor, c.accent);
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
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.skinDefaults.gui.moc"
