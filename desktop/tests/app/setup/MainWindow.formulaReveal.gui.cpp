// MainWindow GUI e2e — The f(x,y) fields open and close beside the pill in every motion mode, never over it, and under
// Neon the light is led out of the pill (browser settingMirrors.js → revealControls `from`, revealNeon.js).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/control/reveal/controlReveal.hpp"
#include "../../../src/support/control/reveal/revealNeon.hpp"

namespace {
  using stencil::support::MotionMode;

  // Every geometry the pill and the field group take while they play: the pill never squeezed below its width, the
  // group never placed left of the pill's right edge (both in the one row).
  class OverlapWatch : public QObject {
   public:
    OverlapWatch(QWidget* pill, QWidget* group) : pill(pill), group(group), pillW(pill->width()) {
      pill->installEventFilter(this);
      group->installEventFilter(this);
    }
    ~OverlapWatch() override {
      if (pill) pill->removeEventFilter(this);
      if (group) group->removeEventFilter(this);
    }
    QString fault;

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (e->type() != QEvent::Move && e->type() != QEvent::Resize) return false;
      if (o == pill && pill->width() < pillW && fault.isEmpty())
        fault = QString("the pill was squeezed to %1px of %2").arg(pill->width()).arg(pillW);
      if (group->isVisible() && group->width() > 0 && group->x() < pill->x() + pill->width() && fault.isEmpty())
        fault = QString("the fields stood at x=%1, over the pill (%2..%3)")
                    .arg(group->x()).arg(pill->x()).arg(pill->x() + pill->width());
      return false;
    }

   private:
    QPointer<QWidget> pill, group;
    int pillW;
  };

  QWidget* neonLight(QWidget* win) {
    return win->findChild<QWidget*>(QString::fromLatin1(stencil::gui::REVEAL_NEON_OBJECT_NAME));
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::support::setMotionMode(MotionMode::PARTICLES); }

  void formulaFieldsNeverOverlapThePillInAnyMode() {
    auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* pill = win.findChild<QCheckBox*>("formulaPill");
    QWidget* group = win.tools.formulaGroup;
    QVERIFY(pill && group && win.tools.formulaX && win.tools.formulaY);
    QCOMPARE(group->parentWidget(), pill->parentWidget());
    if (pill->isChecked()) pill->setChecked(false);
    QTRY_VERIFY_WITH_TIMEOUT(!group->isVisible(), stencil::gui::CONTROL_REVEAL_OUT_MS + 3000);
    settleLayout(&win, 300);
    const int landMs = stencil::gui::CONTROL_REVEAL_IN_MS + 3000;
    const auto landed = [&] {
      return group->graphicsEffect() == nullptr && !neonLight(&win)
             && !group->property(stencil::gui::REVEAL_SLIDE_PROPERTY).value<QObject*>();
    };

    for (const MotionMode mode : {MotionMode::PARTICLES, MotionMode::WATER, MotionMode::FIRE, MotionMode::SLIDE,
                                  MotionMode::NEON, MotionMode::TRANSITION, MotionMode::NONE}) {
      const QString name = stencil::support::motionModeKey(mode);
      stencil::support::setMotionMode(mode);
      OverlapWatch watch(pill, group);
      const QPoint pillEdge(pill->mapTo(&win, QPoint(pill->width(), pill->height() / 2)));

      pill->setChecked(true);
      if (mode == MotionMode::NEON) {
        QTRY_VERIFY2(neonLight(&win), qPrintable(name + ": no light over the opening fields"));
        QVERIFY2(neonLight(&win)->geometry().contains(pillEdge),
                 qPrintable(name + ": the light is not led out of the pill"));
      }
      QTRY_VERIFY_WITH_TIMEOUT(landed() && win.tools.formulaX->width() == 180, landMs);
      settleLayout(&win, 300);
      QVERIFY2(watch.fault.isEmpty(), qPrintable(name + " open: " + watch.fault));
      const int gap = group->x() - (pill->x() + pill->width());
      QVERIFY2(gap >= 5, qPrintable(QString("%1: the fields stand %2px from the pill").arg(name).arg(gap)));
      QCOMPARE(win.tools.formulaY->x() - (win.tools.formulaX->x() + win.tools.formulaX->width()), 6);

      pill->setChecked(false);
      if (mode == MotionMode::NEON)
        QTRY_VERIFY2(neonLight(&win), qPrintable(name + ": no light over the closing fields"));
      QTRY_VERIFY_WITH_TIMEOUT(!group->isVisible() && landed(), stencil::gui::CONTROL_REVEAL_OUT_MS + 3000);
      settleLayout(&win, 300);
      QVERIFY2(watch.fault.isEmpty(), qPrintable(name + " close: " + watch.fault));
      beat();
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.formulaReveal.gui.moc"
