// MainWindow GUI e2e — a vice chat row's "⋯" against the browser's (css/components/projects/rowMenu.css, cards.css):
// the bubble leaves the button its 21px and 6px gap, so it stands whole on the transcript's camo, every side.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "ChatDock.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QEnterEvent>
#include <QScrollArea>
#include <QToolButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
    QTest::qWait(300);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanupTestCase() {
    if (support::isVice()) support::applyViceLook(false);
    support::setSkin(support::Skin::DEFAULT);
  }

  void theRowMenuStandsInsideTheTranscript() {
    for (const bool swapped : {false, true}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      openLoaded(win);
      if (!support::isVice()) dress(win);   // the word toggles the skin
      win.resize(1300, 820);
      QVERIFY(support::isVice());
      win.acts.chat->trigger();
      QTest::qWait(400);
      auto* dock = win.findChild<stencil::gui::ChatDock*>();
      QVERIFY(dock && dock->isVisible());
      dock->setChatSwapSides(swapped);
      const QString longText = QStringLiteral("crop ten percent off every edge and then make the whole picture sepia, please, twice over");
      dock->appendUser(longText);
      dock->appendAssistant(longText + QStringLiteral(" — done, the picture is cropped and toned."));
      QTest::qWait(600);
      QScrollArea* scroll = nullptr;
      for (auto* s : dock->findChildren<QScrollArea*>()) if (s->isVisible() && (!scroll || s->height() > scroll->height())) scroll = s;
      QVERIFY(scroll);
      // The rim covers the transcript's padding (windows.css --vc-frame over chat.css #chat-panel's): its content box shows.
      const QMargins pad = scroll->widget() && scroll->widget()->layout() ? scroll->widget()->layout()->contentsMargins() : QMargins();
      const QRect seen = QRect(scroll->viewport()->mapTo(dock, QPoint()), scroll->viewport()->size()).adjusted(pad.left(), 0, -pad.right(), 0);
      int checked = 0;
      for (const char* kind : {"chatCardUser", "chatCardAssistant"}) {
        QFrame* card = nullptr;
        for (auto* c : dock->findChildren<QFrame*>(QString::fromLatin1(kind))) card = c;
        QVERIFY(card);
        QEnterEvent enter(QPointF(4, 4), QPointF(4, 4), card->mapToGlobal(QPointF(4, 4)));
        QApplication::sendEvent(card, &enter);
        QTest::qWait(250);
        auto* more = qobject_cast<QToolButton*>(card->property("chatMoreBtn").value<QObject*>());
        QVERIFY(more);
        QTRY_VERIFY(more->isVisible());
        const QRect at(more->mapTo(dock, QPoint()), more->size());
        if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR"))
          dock->grab().save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + QStringLiteral("/chat-row-%1-%2-desktop.png").arg(kind).arg(swapped ? "swapped" : "plain"));
        QVERIFY2(seen.contains(at), qPrintable(QStringLiteral("%1 %2: the ⋯ at %3,%4 %5x%6 leaves the transcript %7,%8 %9x%10")
                                                  .arg(kind).arg(swapped).arg(at.x()).arg(at.y()).arg(at.width()).arg(at.height())
                                                  .arg(seen.x()).arg(seen.y()).arg(seen.width()).arg(seen.height())));
        const QRect bubble(card->mapTo(dock, QPoint()), card->size());
        QVERIFY2(!bubble.intersects(at), "the ⋯ stands beside its bubble, never on it");
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(card, &leave);
        ++checked;
      }
      QCOMPARE(checked, 2);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.viceChatRow.gui.moc"
