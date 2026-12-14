// MainWindow GUI e2e — A selector's row dragged onto the canvas (support/drag/listItemDrag) previews it with the
// list still open, picks it once on the drop and puts it back elsewhere; Settings' "Preview on hover in
// selectors" gates the rested hover alone; the fit icon over the canvas eases to fit and back (app/drag).
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "motionPrefs.hpp"
#include "uiTimings.hpp"
#include "zoomCore.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); }
  static QPoint offCanvas(const MainWindow& win) {
    return win.tools.headerToolbar->mapToGlobal(QPoint(win.tools.headerToolbar->width() - 30, 12));
  }
  static void shot(MainWindow& win, const char* name) {
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (dir.isEmpty()) return;
    QDir().mkpath(dir);
    win.grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
  }
  // The list's row holding `value`, opened under the combo.
  static QModelIndex openRow(QComboBox* box, const QString& value) {
    auto* combo = static_cast<stencil::gui::SearchComboBox*>(box);
    combo->showPopup();
    QListView* list = combo->popupList();
    for (int r = 0; r < list->model()->rowCount(); ++r)
      if (list->model()->index(r, 0).data(Qt::UserRole).toString() == value) return list->model()->index(r, 0);
    return {};
  }
  static QPoint rowCentre(QListView* list, const QModelIndex& idx) {
    return list->viewport()->mapToGlobal(list->visualRect(idx).center());
  }
  static void setHoverPreview(MainWindow& win, bool on) {
    stencil::gui::Settings s = win.settings;
    s.hoverPreview = on;
    win.applySettings(s, false);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aFilterRowDraggedOntoTheCanvasPreviewsWithTheListOpenAndPicksOnce() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    setHoverPreview(win, false);   // the drag works whatever the setting says
    auto* combo = static_cast<stencil::gui::SearchComboBox*>(win.tools.imageFilter);
    const QModelIndex sepia = openRow(combo, QStringLiteral("sepia"));
    QVERIFY(sepia.isValid() && combo->popupWindow()->isVisible());
    QListView* list = combo->popupList();
    QWidget* port = list->viewport();
    const int steps = win.canvas->historySize();
    iconMouse(port, QEvent::MouseButtonPress, rowCentre(list, sepia));
    iconMouse(port, QEvent::MouseMove, canvasMid(win));
    QCOMPARE(win.canvas->getImageFilter(), QStringLiteral("sepia"));
    QVERIFY2(combo->popupWindow()->isVisible(), "the list stays open through the drag");
    QCOMPARE(win.settings.imageFilter, QStringLiteral("none"));
    QCOMPARE(win.canvas->historySize(), steps);
    QCOMPARE(dropGlows(win, stencil::support::DROP_GLOW_NAME), 2);   // the canvas and its own selector
    shot(win, "filter-1-preview");
    iconMouse(port, QEvent::MouseMove, offCanvas(win));
    QCOMPARE(win.canvas->getImageFilter(), QStringLiteral("none"));
    iconMouse(port, QEvent::MouseButtonRelease, offCanvas(win));
    QApplication::processEvents();
    QVERIFY2(combo->popupWindow()->isVisible(), "released elsewhere, the list stays open as it was");
    QCOMPARE(combo->currentData().toString(), QStringLiteral("none"));
    QCOMPARE(win.canvas->historySize(), steps);
    iconMouse(port, QEvent::MouseButtonPress, rowCentre(list, sepia));
    iconMouse(port, QEvent::MouseMove, canvasMid(win));
    iconMouse(port, QEvent::MouseButtonRelease, canvasMid(win));
    QTRY_COMPARE(win.settings.imageFilter, QStringLiteral("sepia"));
    QCOMPARE(combo->currentData().toString(), QStringLiteral("sepia"));
    QTRY_VERIFY(!combo->popupWindow()->isVisible());
    QCOMPARE(win.canvas->historySize(), steps + 1);   // one step, as a pick
    QCOMPARE(dropGlows(win, stencil::support::DROP_GLOW_NAME), 0);
    shot(win, "filter-2-applied");
    setHoverPreview(win, true);
  }

  void anEscapedRowDragPutsTheValueBack() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    auto* combo = static_cast<stencil::gui::SearchComboBox*>(win.tools.compareCombo);
    const QModelIndex split = openRow(combo, QStringLiteral("vertical"));
    QListView* list = combo->popupList();
    iconMouse(list->viewport(), QEvent::MouseButtonPress, rowCentre(list, split));
    iconMouse(list->viewport(), QEvent::MouseMove, canvasMid(win));
    QCOMPARE(win.canvas->getCompareMode(), QStringLiteral("vertical"));
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(list, &esc);
    QTRY_COMPARE(win.canvas->getCompareMode(), QStringLiteral("none"));
    QCOMPARE(combo->currentData().toString(), QStringLiteral("none"));
    combo->hidePopup();
  }

  void theHoverPreviewSettingGatesOnlyTheRestedHover() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    auto* combo = static_cast<stencil::gui::SearchComboBox*>(win.tools.imageFilter);
    const int rest = stencil::support::uiTimings().previewHoverMs + 120;
    setHoverPreview(win, true);
    QVERIFY(stencil::support::hoverPreview());
    QModelIndex bw = openRow(combo, QStringLiteral("bw"));
    emit combo->popupList()->entered(bw);
    QTRY_COMPARE_WITH_TIMEOUT(win.canvas->getImageFilter(), QStringLiteral("bw"), rest * 3);
    combo->hidePopup();
    QCOMPARE(win.canvas->getImageFilter(), QStringLiteral("none"));
    setHoverPreview(win, false);   // live: the next hover, no reopen of the window
    QVERIFY(!stencil::support::hoverPreview());
    bw = openRow(combo, QStringLiteral("bw"));
    emit combo->popupList()->entered(bw);
    QTest::qWait(rest);
    QCOMPARE(win.canvas->getImageFilter(), QStringLiteral("none"));
    combo->hidePopup();
    // Stored as the neighbouring Multiple windows switch is, default on.
    QVERIFY(stencil::gui::Settings().hoverPreview);
    const QJsonObject o = stencil::gui::fileStore::settingsToJson(win.settings);
    QCOMPARE(o.value("hoverPreview").toBool(true), false);
    QCOMPARE(stencil::gui::fileStore::settingsFromJson(o).hoverPreview, false);
    setHoverPreview(win, true);
  }

  void theSettingsRowSitsRightAfterMultipleWindows() {
    stencil::gui::Settings s;
    s.hoverPreview = false;
    stencil::gui::SettingsDialog dlg(s);
    dlg.resize(760, 700);
    dlg.show();
    QTRY_VERIFY(dlg.isVisible());
    auto* box = dlg.findChild<QCheckBox*>(QStringLiteral("hoverPreviewCheck"));
    QVERIFY(box && !box->isChecked());
    QCOMPARE(box->toolTip(), QStringLiteral("On: resting the pointer on an item of an open list previews it on the "
                                            "image. Off: a click picks it — drag an item onto the image to preview it "
                                            "there, and release to apply"));
    QLabel *multi = nullptr, *hover = nullptr;
    for (QLabel* l : dlg.findChildren<QLabel*>()) {
      if (l->text() == QStringLiteral("Multiple windows")) multi = l;
      if (l->text() == QStringLiteral("Preview on hover in selectors")) hover = l;
    }
    QVERIFY(multi && hover);
    const int a = multi->mapTo(&dlg, QPoint()).y(), b = hover->mapTo(&dlg, QPoint()).y();
    QVERIFY2(b > a && b - a < 2 * multi->parentWidget()->height() + 4, "directly after Multiple windows");
    box->setChecked(true);
    QVERIFY(dlg.result().hoverPreview);
    dlg.reject();
  }

  void theFitIconOverTheCanvasEasesToFitAndBack() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    const QByteArray noAnim = qgetenv("STENCIL_NO_ANIM");
    qunsetenv("STENCIL_NO_ANIM");   // the eased path, as the motion modes but None play it
    const auto restoreEnv = qScopeGuard([noAnim] { qputenv("STENCIL_NO_ANIM", noAnim); });
    win.setZoom(2.0);
    const double fit = stencil::core::clampScale(win.parts.view.fitScale());
    QWidget* icon = win.tools.zoomFitBtn;
    shot(win, "fit-0-before");
    liftIcon(icon);
    iconMouse(icon, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.parts.view.fitAnim, "the zoom eases to fit");
    QTRY_VERIFY(std::abs(win.canvas->getScale() - fit) < 1e-3);
    shot(win, "fit-1-preview");
    iconMouse(icon, QEvent::MouseMove, offCanvas(win));
    QVERIFY2(win.parts.view.fitAnim, "…and eases back");
    QTRY_VERIFY(std::abs(win.canvas->getScale() - 2.0) < 1e-3);
    shot(win, "fit-2-reverted");
    iconMouse(icon, QEvent::MouseMove, canvasMid(win));
    dropIcon(icon, canvasMid(win));
    QTRY_VERIFY(std::abs(win.canvas->getScale() - fit) < 1e-3);
    QTest::qWait(400);
    QVERIFY2(std::abs(win.canvas->getScale() - fit) < 1e-3, "dropped on the canvas, the fit stays");
    shot(win, "fit-3-applied");
    stencil::support::setMotionMode(stencil::support::MotionMode::NONE);
    win.setZoom(2.0);
    liftIcon(icon);
    iconMouse(icon, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(!win.parts.view.fitAnim && std::abs(win.canvas->getScale() - fit) < 1e-3, "motion None: at once");
    dropIcon(icon, offCanvas(win));
    QVERIFY(std::abs(win.canvas->getScale() - 2.0) < 1e-3);
    stencil::support::setMotionMode(stencil::support::MotionMode::PARTICLES);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.dragPreviewLists.gui.moc"
