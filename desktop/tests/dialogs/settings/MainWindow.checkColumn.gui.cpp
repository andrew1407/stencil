// MainWindow GUI e2e — the Visual settings' check boxes (dialogs/settings/SettingsDialog.cpp addCheck): every box
// ends on the column's right edge whatever its object name, and its mark has the pixels a Retina screen draws.
// Shared ground: MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"

#include <QStyleOptionButton>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void everyBoxEndsOnTheColumnsRightEdge() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::SettingsDialog dlg(win.settings, &win);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    auto* combo = dlg.findChild<QComboBox*>(QStringLiteral("notifyChannelCombo"));
    QVERIFY(combo);
    const int edge = combo->mapTo(&dlg, QPoint(combo->width(), 0)).x();
    const auto boxes = dlg.findChildren<QCheckBox*>();
    QVERIFY2(boxes.size() >= 4, "sync, windows, hover preview and edge reveal");
    for (const QCheckBox* box : boxes) {
      QStyleOptionButton opt;
      opt.initFrom(box);
      const QRect mark = box->style()->subElementRect(QStyle::SE_CheckBoxIndicator, &opt, box);
      QCOMPARE(mark.size(), QSize(15, 15));   // the browser's box, its border included (controls.css)
      const int right = box->mapTo(&dlg, QPoint(mark.x() + mark.width(), 0)).x();
      QVERIFY2(right == edge, qPrintable(QStringLiteral("%1 ends at %2, the column at %3")
                                             .arg(box->objectName()).arg(right).arg(edge)));
    }
  }

  void theMarksCarryRetinaPixels() {
    for (const char* art : {"check", "check-dark", "radio-dot", "radio-dot-dark"}) {
      const QImage mark(QStringLiteral(":/icons/%1@2x.png").arg(QLatin1String(art)));   // Qt's own @2x lookup finds it
      QVERIFY2(mark.size() == QSize(32, 32), art);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.checkColumn.gui.moc"
