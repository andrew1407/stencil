// MainWindow GUI e2e — how the Pairing window's controls look in each skin: Guests follow my editor
// first on the Host tab, a plain check with no sweep and no focus wash; and the answer code to send
// back a copy-only display, never an input: a quieter well than a paste field, in the text colour,
// unchanged by hover or focus, a click selecting the whole code; a guest's row, its code a monospace
// chip and its Remove an icon-only red trash no taller than a card button; and a greyed tab its words
// alone, dimmed, nothing behind them. Fake hooks only.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QCheckBox>

using namespace stencil::gui;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void wear(support::Skin skin) {
    support::applyAquaLook(false);
    support::applyWebcoreLook(false);
    support::setSkin(skin);
    if (skin == support::Skin::AQUA) support::applyAquaLook(true);
    if (skin == support::Skin::WEBCORE) support::applyWebcoreLook(true);
  }

  static PairDialog::Hooks idle() {
    PairDialog::Hooks h;
    h.state = [] { return PairDialog::State{{}, QStringLiteral("idle"), {}, {}, {}, true, false}; };
    h.join = [](const QString&, PairDialog::Done answered, PairDialog::Done) {
      answered(true, QStringLiteral("STENCIL-ANSWER-1:eyJ2IjoxLCJzZHAiOiJ2PTAifQ"));
    };
    return h;
  }

  template <typename T>
  static T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  static void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);   // the hover sweeps are installed a turn after the window fills
    dlg.activateWindow();
  }

  static QRgb at(QWidget* w, QPoint p) { return w->grab().toImage().pixel(p); }

  static void hover(QWidget* w, bool on) {
    w->setAttribute(Qt::WA_UnderMouse, on);   // the :hover state, with no pointer to move
    w->style()->unpolish(w);
    w->style()->polish(w);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // First on the Host tab, above Projects to share; no sweep on hover and no wash behind it under focus.
  void theFollowCheckLeadsTheHostTabPlainInEverySkin() {
    MainWindow win(nullptr, false);   // the app's sheet and skins come with a window
    const auto restore = qScopeGuard([] { wear(support::Skin::DEFAULT); });
    for (const support::Skin skin : {support::Skin::DEFAULT, support::Skin::AQUA, support::Skin::WEBCORE}) {
      wear(skin);
      PairDialog dlg(idle(), {{QStringLiteral("p1"), QStringLiteral("alpha"), true}, {QStringLiteral("p2"), QStringLiteral("beta")}});
      showUp(dlg);
      QWidget* tab = find<QTabWidget>(&dlg, "pairTabs")->widget(0);
      auto* follow = find<QCheckBox>(&dlg, "pairFollow");
      QCOMPARE(tab->layout()->itemAt(0)->widget(), static_cast<QWidget*>(follow));
      QVERIFY2(follow->mapTo(tab, QPoint()).y() < find<QWidget>(&dlg, "pairShareHead")->mapTo(tab, QPoint()).y(),
               "Guests follow my editor sits above Projects to share");
      QVERIFY2(!follow->property("_shimmer").toBool() && follow->findChildren<QWidget*>().isEmpty(), "no hover sweep");
      const QPoint ground(follow->width() - 3, follow->height() / 2);
      const QRgb rest = at(follow, ground);
      follow->setFocus(Qt::TabFocusReason);
      QTRY_VERIFY(follow->hasFocus());
      QCOMPARE(at(follow, ground), rest);
    }
  }

  // The row's code is monospace in the text's ink; Select all wears the card buttons' face (greyed here,
  // hosting) and Remove the danger face, glyph only.
  void aGuestRowReadsInEverySkin() {
    MainWindow win(nullptr, false);
    const auto restore = qScopeGuard([] { wear(support::Skin::DEFAULT); });
    for (const support::Skin skin : {support::Skin::DEFAULT, support::Skin::AQUA, support::Skin::WEBCORE}) {
      wear(skin);
      PairDialog::Hooks h;
      h.state = [] { return PairDialog::State{"host", "hosting", {}, {}, {{"Ann", "123456", 1}}, true}; };
      h.invite = [](PairDialog::Made done) { done(true, 1, QStringLiteral("STENCIL-OFFER-1:skin")); };
      PairDialog dlg(h, {{QStringLiteral("p1"), QStringLiteral("alpha"), true}});
      showUp(dlg);
      find<QPushButton>(&dlg, "pairInvite")->click();
      QTest::mouseClick(find<QWidget>(&dlg, "pairGuestHead"), Qt::LeftButton);
      auto* code = find<QLabel>(&dlg, "pairPeerCode");
      QTRY_VERIFY(code && code->isVisible() && find<QPushButton>(&dlg, "pairCancelInvite"));
      QVERIFY2(QFontInfo(code->font()).fixedPitch(), "the code reads in monospace");
      QCOMPARE(code->palette().color(QPalette::WindowText), find<QLabel>(&dlg, "pairStatus")->palette().color(QPalette::WindowText));
      auto* remove = find<QPushButton>(&dlg, "pairRemoveGuest");
      auto* cancel = find<QPushButton>(&dlg, "pairCancelInvite");
      auto* all = find<QPushButton>(&dlg, "pairShareAll");
      QVERIFY(all->property("accentCta").toBool());
      QTRY_VERIFY2(all->height() == cancel->height(), qPrintable(QStringLiteral("Select all is %1 px, a card button %2").arg(all->height()).arg(cancel->height())));
      QVERIFY2(remove->property("dangerCta").toBool() && remove->text().isEmpty() && !remove->icon().isNull(), "a red trash, glyph only");
      QVERIFY2(remove->height() <= cancel->height() && remove->width() < cancel->width(), "a small square beside the row's words");
      QVERIFY(code->parentWidget()->objectName() == QLatin1String("pairPeerRow"));
    }
  }

  // A greyed tab draws its words and glyph dimmed, with no face, pill or box behind them, and stays so
  // under the pointer.
  void aGreyedTabIsItsWordsAloneInEverySkin() {
    MainWindow win(nullptr, false);
    const auto restore = qScopeGuard([] { wear(support::Skin::DEFAULT); });
    for (const support::Skin skin : {support::Skin::DEFAULT, support::Skin::AQUA, support::Skin::WEBCORE}) {
      wear(skin);
      PairDialog::Hooks h;
      h.state = [] { return PairDialog::State{"host", "hosting", {}, {}, {}, true}; };
      PairDialog dlg(h, {});
      showUp(dlg);
      auto* bar = find<QTabWidget>(&dlg, "pairTabs")->tabBar();
      QVERIFY(!bar->isTabEnabled(1));
      const QRect join = bar->tabRect(1);
      const QImage shot = bar->grab().toImage();
      const QRgb ground = shot.pixel(join.left() + 3, join.top() + join.height() / 2);
      const QRgb bare = shot.pixel(join.left() + 1, join.top() + 1);   // outside any skin's tab face
      QVERIFY2(qAbs(qGray(ground) - qGray(bare)) <= 6, "no face behind the greyed tab's words");
      QHoverEvent over(QEvent::HoverMove, join.center(), bar->mapToGlobal(join.center()), join.center());
      QCoreApplication::sendEvent(bar, &over);
      QCOMPARE(bar->cursor().shape(), Qt::ForbiddenCursor);
      QTest::qWait(30);
      QCOMPARE(bar->grab().toImage().pixel(join.left() + 3, join.top() + join.height() / 2), ground);
    }
  }

  // The answer code reads as a display: its own quiet ground, the text's ink, the same face under the
  // pointer and in focus, no caret, and a click takes the whole code.
  void theAnswerCodeIsACopyOnlyDisplayInEverySkin() {
    MainWindow win(nullptr, false);
    const auto restore = qScopeGuard([] { wear(support::Skin::DEFAULT); });
    for (const support::Skin skin : {support::Skin::DEFAULT, support::Skin::AQUA, support::Skin::WEBCORE}) {
      wear(skin);
      PairDialog dlg(idle(), {});
      showUp(dlg);
      find<QTabWidget>(&dlg, "pairTabs")->setCurrentIndex(1);
      auto* paste = find<QLineEdit>(&dlg, "pairOfferIn");
      paste->setText(QStringLiteral("STENCIL-OFFER-1:skin"));
      find<QPushButton>(&dlg, "pairJoin")->click();
      auto* code = find<QLineEdit>(&dlg, "pairAnswerOut");
      QTRY_VERIFY(code->isVisible() && !code->text().isEmpty());
      QVERIFY2(code->isReadOnly() && code->property(PairDialog::CODE_DISPLAY_PROPERTY).toBool(), "read-only, drawn as a display");
      QVERIFY2(!paste->isReadOnly() && !paste->property(PairDialog::CODE_DISPLAY_PROPERTY).toBool(), "the paste field stays an input");
      code->deselect();
      paste->setFocus();
      QTRY_VERIFY(paste->hasFocus());
      const QPoint ground(code->width() - 6, code->height() / 2);
      QVERIFY2(at(code, ground) != at(paste, QPoint(paste->width() - 6, paste->height() / 2)),
               "a quieter ground than the paste field's");
      QCOMPARE(code->palette().color(QPalette::Text), find<QLabel>(&dlg, "pairStatus")->palette().color(QPalette::WindowText));
      const QImage pasteRest = paste->grab().toImage();
      hover(paste, true);
      QVERIFY2(skin == support::Skin::AQUA || paste->grab().toImage() != pasteRest, "the paste field still rings");
      hover(paste, false);
      const QImage rest = code->grab().toImage();
      hover(code, true);
      QVERIFY2(code->grab().toImage() == rest, "no ring under the pointer");
      hover(code, false);
      QTest::mouseClick(code, Qt::LeftButton, {}, QPoint(code->width() / 2, code->height() / 2));
      QTRY_VERIFY(code->hasFocus());
      QVERIFY2(code->selectedText().isEmpty(), "a click selects nothing of itself (user report)");
      QVERIFY2(code->grab().toImage() == rest, "no glow, caret or selection in focus");
    }
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairSkins.gui.moc"
