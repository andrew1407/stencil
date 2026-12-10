// MainWindow GUI e2e — the floating chat's resize handles (browser chat/resize.css .chat-float-handle-*): eight of
// them while it floats, none docked, the right one's drag widening the window, lit in the accent, in every skin; and
// its corners round at the skin's #chat-panel radius.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/llm/dock/ChatDock.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/SkinTraits.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/tip/tipContent.hpp"

#include <QFontDatabase>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QList<QWidget*> grips(QWidget* dock) {
    QList<QWidget*> on;
    for (QWidget* g : dock->findChildren<QWidget*>(QStringLiteral("chatFloatGrip"))) if (g->isVisible()) on << g;
    return on;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); stencil::gui::fileStore::saveSkin(QString(), nullptr); }
  void cleanup() {
    support::applyWebcoreLook(false), support::applyAquaLook(false), support::applyRetrowaveLook(false), support::applyViceLook(false);
    support::applyDestinyLook(false), support::applyCreedLook(false), support::applyPlayStencilLook(false), support::applyFeelStencilLook(false);
    support::setSkin(support::Skin::DEFAULT);
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theFloatingChatWearsItsGrips_data() {
    QTest::addColumn<QString>("word");
    for (const char* w : {"", "playstencil", "feelstencil", "lookofdestiny", "bewisenovice", "stencilcreed", "retrowave", "webcore", "somefruitcompany"})
      QTest::newRow(*w ? w : "plain") << QString::fromLatin1(w);
  }
  void theFloatingChatWearsItsGrips() {
    QFETCH(QString, word);
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    QVERIFY(shown(win));
    dress(win, word.toLatin1().constData());
    QTest::qWait(word.isEmpty() ? 0 : 1500);
    auto* chat = win.findChild<QAction*>("actChat");
    QVERIFY(chat);
    chat->setChecked(true);
    auto* dock = win.findChild<stencil::gui::ChatDock*>();
    QVERIFY(dock);
    QTRY_VERIFY(dock->isVisible());
    QCOMPARE(grips(dock).size(), 0);
    // resize.css: lit in --accent, webcore's in its focus ink.
    if (word != QLatin1String("webcore"))
      QCOMPARE(support::skinLook().gripInk(stencil::gui::currentPalette(), support::skinDark()).lit.rgb(), stencil::gui::currentPalette().accent.rgb());
    dock->setFloating(true);
    QTRY_VERIFY(dock->isFloating());
    QTest::qWait(300);
    QTRY_COMPARE(grips(dock).size(), 8);
    // The browser's .chat-header heights (vice's under its 8px slant), and .chat-empty's first chip 16px below it.
    QWidget* bar = dock->findChild<QWidget*>(QStringLiteral("chatTitleBar"));
    QWidget* chip = dock->findChild<QWidget*>(QStringLiteral("chatSuggestChip"));
    QVERIFY(bar && chip);
    const QHash<QString, int> heads{{"bewisenovice", 43}, {"webcore", 22}, {"somefruitcompany", 32}};
    QCOMPARE(bar->height(), heads.value(word, 34));
    QCOMPARE(chip->mapTo(dock, QPoint()).y() - bar->geometry().bottom() - 1, 16);
    if (word != QLatin1String("bewisenovice")) QCOMPARE(chip->mapTo(dock, QPoint()).x() - bar->x(), 14);   // vice: its slant's inset
    if (word.isEmpty() && QFontDatabase::hasFamily(QStringLiteral("Arial")))   // shell.css body: Arial
      QCOMPARE(chip->font().family(), QStringLiteral("Arial"));
    QWidget* east = nullptr;
    for (QWidget* g : grips(dock)) if (g->x() > dock->width() / 2 && g->height() > 40) east = g;
    QVERIFY(east);
    QEnterEvent in(QPointF(2, 20), QPointF(2, 20), east->mapToGlobal(QPointF(2, 20)));
    QCoreApplication::sendEvent(east, &in);
    QTest::qWait(300);
    const QImage shot = dock->grab().toImage();
    keepForCompare(shot, QStringLiteral("float_%1.png").arg(word.isEmpty() ? "plain" : word));
    const bool round = support::skinTraits().chatPanelRadiusPx >= 10;
    for (const QPoint corner : {QPoint(0, 0), QPoint(shot.width() - 1, 0), QPoint(0, shot.height() - 1), QPoint(shot.width() - 1, shot.height() - 1)})
      QVERIFY2((qAlpha(shot.pixel(corner)) == 0) == round, qPrintable(QStringLiteral("corner %1,%2 alpha %3").arg(corner.x()).arg(corner.y()).arg(qAlpha(shot.pixel(corner)))));
    const int before = dock->width();
    QTest::mousePress(east, Qt::LeftButton, {}, QPoint(2, 20));
    QMouseEvent move(QEvent::MouseMove, QPointF(42, 20), east->mapToGlobal(QPointF(42, 20)), Qt::NoButton, Qt::LeftButton, {});
    QCoreApplication::sendEvent(east, &move);
    QTest::mouseRelease(east, Qt::LeftButton, {}, QPoint(42, 20));
    QTRY_COMPARE(dock->width(), before + 40);
    dock->setFloating(false);
    QTRY_COMPARE(grips(dock).size(), 0);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatFloatGrips.gui.moc"
