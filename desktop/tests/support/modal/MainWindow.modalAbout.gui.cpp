// MainWindow GUI e2e — the about row (support/modal/about/footer.cpp): the Keyboard Shortcuts and
// the Controls & Shortcuts Info lists end with the app's version, the ecosystem and the source code link
// with its copy button, read from common/config/about.json and desktop/CMakeLists.txt, scrolling with the
// rows; the copy toasted and both reached by the keyboard; how it looks is the UI pins'.
#include "../../MainWindowTip.gui.hpp"
#include "InfoDialog.hpp"
#include "ShortcutsDialog.hpp"
#include "AppTooltip.hpp"

#include <QClipboard>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QToolButton>

// Takes the about link's open in place of the OS's opener.
class UrlCatcher : public QObject {
  Q_OBJECT
 public:
  QList<QUrl> opened;
 public slots:
  void open(const QUrl& url) { opened << url; }
};

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QString repoFile(const QString& rel) {
    return QFileInfo(QStringLiteral(__FILE__)).absoluteDir().absoluteFilePath(QStringLiteral("../../../../") + rel);
  }
  static QByteArray read(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }
  static QString cmakeVersion() {
    static const QRegularExpression project(QStringLiteral("project\\(stencil VERSION ([0-9.]+)"));
    return project.match(QString::fromUtf8(read(repoFile(QStringLiteral("desktop/CMakeLists.txt"))))).captured(1);
  }
  static QJsonObject about() { return QJsonDocument::fromJson(read(QStringLiteral(":/config/about.json"))).object(); }

  // The window's one about row is the scrolling column's last item, below every row that shows.
  static QWidget* lastInScroll(QDialog& dlg, const char* name) {
    const QList<QWidget*> bars = dlg.findChildren<QWidget*>(QStringLiteral("modalAboutBar"));
    if (bars.size() != 1) return nullptr;
    auto* scroll = dlg.findChild<QScrollArea*>(QStringLiteral("modalScroll"));
    QWidget* content = scroll ? scroll->widget() : nullptr;
    if (!content || !content->isAncestorOf(bars.first()) || !bars.first()->isVisible()) return nullptr;
    QLayout* col = content->layout();
    col->activate();
    if (col->itemAt(col->count() - 1)->widget() != bars.first()) return nullptr;
    for (QWidget* w : content->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
      if (w != bars.first() && w->isVisible() && w->geometry().bottom() >= bars.first()->geometry().top()) {
        qWarning("%s: %s sits below the about row", name, qPrintable(w->objectName()));
        return nullptr;
      }
    return bars.first();
  }

  // The row shows the version, the ecosystem at its true centre and the underlined link with its copy
  // button, and never widens the window: every part elides.
  static void checkAbout(QDialog& dlg, const char* name) {
    const QString repo = about().value("repository").toString();
    QVERIFY2(!repo.isEmpty(), "about.json names the repository");
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QWidget* bar = lastInScroll(dlg, name);
    QVERIFY2(bar, qPrintable(QString(name) + ": one about row, the scrolling column's last item"));
    auto* version = bar->findChild<QLabel*>(QStringLiteral("modalAbout"));
    auto* ecosystem = bar->findChild<QLabel*>(QStringLiteral("modalAboutEco"));
    QVERIFY(version && ecosystem);
    QVERIFY(!cmakeVersion().isEmpty());
    QCOMPARE(version->text(), QString("v") + cmakeVersion());
    QCOMPARE(ecosystem->text(), about().value("ecosystem").toString());
    auto* link = bar->findChild<QLabel*>(QStringLiteral("modalAboutLink"));
    QVERIFY(link);
    QCOMPARE(link->text(), QString("source code"));
    QCOMPARE(link->property("url").toString(), repo);
    auto* copy = bar->findChild<QToolButton*>(QStringLiteral("modalAboutCopy"));
    QVERIFY(copy);
    QCOMPARE(copy->toolTip(), QString("Copy source code link"));
    QVERIFY2(link->toolTip().isEmpty(), "the link never shows its address, not even as a tooltip");
    QCursor::setPos(copy->mapToGlobal(copy->rect().center()));
    stencil::guitest::sendToolTipTo(copy);
    QVERIFY2(stencil::gui::appTooltip()->isVisible(), "the copy button's hover shows its tooltip");
    QCOMPARE(stencil::gui::appTooltip()->getOwner(), static_cast<QWidget*>(copy));
    const auto x = [bar](QWidget* w) { return w->mapTo(bar, w->rect().center()).x(); };
    QVERIFY2(x(version) < x(ecosystem) && x(ecosystem) < x(link) && x(link) < x(copy), "version, ecosystem, link, copy");
    QVERIFY2(qAbs(x(ecosystem) - bar->width() / 2) <= 2, "the ecosystem sits at the row's centre");
    QVERIFY2(bar->minimumSizeHint().width() < 120, "the row never sets the window's width: its parts elide");
    QSignalSpy said(&dlg, SIGNAL(toast(QString,bool)));
    QGuiApplication::clipboard()->clear();
    copy->click();
    QCOMPARE(QGuiApplication::clipboard()->text(), repo);
    QCOMPARE(copy->toolTip(), QString("Link copied"));
    QVERIFY2(said.size() == 1 && said.at(0).at(0).toString() == QLatin1String("Source code link copied") && !said.at(0).at(1).toBool(),
             "the copy is toasted, as the browser's copyRepoLink does");
    auto* copied = copy->findChild<QTimer*>(QStringLiteral("modalAboutCopied"));
    QVERIFY(copied && copied->isActive());
    QTRY_VERIFY(copied->remainingTime() < copied->interval() / 2);
    copy->click();
    QVERIFY2(copied->remainingTime() > copied->interval() * 3 / 4 && copy->toolTip() == QLatin1String("Link copied"),
             "a second copy keeps the check its full time");
    QTRY_COMPARE_WITH_TIMEOUT(copy->toolTip(), QString("Copy source code link"), 2000);
    checkKeys(link, copy, repo);
  }

  // Both are reached by Tab and wear the accent while focused (browser :focus-visible); Return opens the link,
  // as an <a>, and copies through the button.
  static void checkKeys(QLabel* link, QToolButton* copy, const QString& repo) {
    UrlCatcher catcher;
    QDesktopServices::setUrlHandler(QUrl(repo).scheme(), &catcher, "open");
    const auto unset = qScopeGuard([&repo] { QDesktopServices::unsetUrlHandler(QUrl(repo).scheme()); });
    link->window()->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(link->window()));
    for (QWidget* w : {static_cast<QWidget*>(link), static_cast<QWidget*>(copy)}) {
      QVERIFY2(w->focusPolicy() & Qt::TabFocus, qPrintable(w->objectName() + " takes keyboard focus"));
      w->setFocus(Qt::TabFocusReason);
      QTRY_VERIFY(w->hasFocus());
      QVERIFY2(w->property("hovered").toBool(), qPrintable(w->objectName() + " wears the accent while focused"));
    }
    QVERIFY2(!link->property("hovered").toBool(), "the link gives it back as the focus leaves");
    link->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(link->hasFocus());
    QTest::keyClick(link, Qt::Key_Return);
    QCOMPARE(catcher.opened, QList<QUrl>{QUrl(repo)});
    QGuiApplication::clipboard()->clear();
    copy->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(copy->hasFocus());
    QTest::keyClick(copy, Qt::Key_Return);
    QCOMPARE(QGuiApplication::clipboard()->text(), repo);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // One row: the list is shorter than the viewport, so the about row waits at its bottom edge.
  void theShortcutsListEndsWithTheAboutRow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::ShortcutsDialog dlg({{QStringLiteral("openConsole"), QStringLiteral("Console"),
                                        QStringLiteral("Alt+Shift+T"), QStringLiteral("Alt+Shift+T")}}, &win);
    checkAbout(dlg, "shortcuts");
    auto* scroll = dlg.findChild<QScrollArea*>(QStringLiteral("modalScroll"));
    QCOMPARE(scroll->verticalScrollBar()->maximum(), 0);
    auto* bar = dlg.findChild<QWidget*>(QStringLiteral("modalAboutBar"));
    QVERIFY2(scroll->widget()->height() - bar->geometry().bottom() <= 16, "a short list leaves the row at the bottom");
  }

  void theInfoListEndsWithTheAboutRowThroughAFilter() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::InfoDialog dlg(&win);
    checkAbout(dlg, "info");
    auto* scroll = dlg.findChild<QScrollArea*>(QStringLiteral("modalScroll"));
    auto* bar = dlg.findChild<QWidget*>(QStringLiteral("modalAboutBar"));
    QVERIFY2(scroll->verticalScrollBar()->maximum() > 0, "the full list scrolls");
    scroll->verticalScrollBar()->setValue(0);
    QVERIFY2(bar->visibleRegion().isEmpty(), "at the top the row is out of view, under the rows");
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QVERIFY2(!bar->visibleRegion().isEmpty(), "scrolled to the bottom, the row shows");
    auto* search = dlg.findChild<QLineEdit*>();
    for (const QString& q : {QStringLiteral("zoom"), QStringLiteral("no such control"), QString()}) {
      search->setText(q);
      QTRY_VERIFY2(lastInScroll(dlg, "info"), qPrintable("after filtering '" + q + "': still one row, last"));
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.modalAbout.gui.moc"
