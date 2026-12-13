// MainWindow GUI e2e — the original skin's accent popover as the browser's .accent-dd-menu: the current preset's row
// in an 18% accent wash, every other row bare, and the box framed in --border-main (user report: the desktop marked
// the current row by its chip alone, in a frameless box).
#include "../../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theCurrentRowWearsTheAccentWash() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    settleLayout(&win, 30);
    const QString original = win.settings.accentColor;
    auto s = win.settings;
    s.accentColor = QStringLiteral("aqua");
    win.applySettings(s, false);
    QColor picked, bare, edge;
    QTimer::singleShot(400, &win, [&] {
      QDialog* pop = win.parts.popover.state.active.data();
      if (!pop) return;
      auto* cur = pop->findChild<QPushButton*>(QStringLiteral("accentRow-aqua"));
      auto* other = pop->findChild<QPushButton*>(QStringLiteral("accentRow-violet"));
      if (cur && other) {
        const QImage shot = pop->grab().toImage();
        const qreal dpr = shot.devicePixelRatio();
        const QString out = qEnvironmentVariable("STENCIL_ACCENT_WASH_SHOT");
        if (!out.isEmpty()) shot.save(out);
        // Past the words, inside each row's rounded box.
        const auto at = [&](QWidget* r) { return shot.pixelColor((QPointF(r->mapTo(pop, QPoint(r->width() - 8, r->height() / 2))) * dpr).toPoint()); };
        picked = at(cur);
        bare = at(other);
        edge = shot.pixelColor(0, int(pop->height() / 2.0 * dpr));   // the box's outermost column
      }
      pop->reject();
    });
    QToolButton* logo = win.tools.logoBtn;
    QVERIFY(logo);
    const QPoint c = logo->rect().center();
    QContextMenuEvent ctx(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
    QApplication::sendEvent(logo, &ctx);   // blocks in the popover's exec until the timer acts
    QVERIFY2(picked.isValid(), "no popover with the aqua and violet rows");
    const QColor accent = stencil::gui::accentPrimary(QStringLiteral("aqua"));
    const QColor wash = stencil::gui::mixSrgb(bare, accent, 0.18);
    const auto near = [](const QColor& a, const QColor& b) {
      return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue()) <= 12;
    };
    QVERIFY2(near(picked, wash), qPrintable(QStringLiteral("current row %1, want the 18% wash %2 over %3").arg(picked.name(), wash.name(), bare.name())));
    QVERIFY2(!near(edge, bare), qPrintable(QStringLiteral("the box's edge %1 is its ground %2: no frame").arg(edge.name(), bare.name())));
    auto restore = win.settings;
    restore.accentColor = original;
    win.applySettings(restore, false);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeAccentWash.gui.moc"
