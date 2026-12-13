// MainWindow GUI e2e — a reply's pictures (llm-chat.md §14): on the bubble with their two buttons, the dropped
// line, the menu's Download and Save image as project rows, saving and opening as new projects, and never in history,
// the saved doc or the shared rows; every skin drawn with the menu open and a clip. Shared ground: replyPicturesGui.hpp.
#include "replyPicturesGui.hpp"

#include "generatedPictures.hpp"
#include "skinPrefs.hpp"
#include "../../support/media/animatedGif.hpp"

#include <QPushButton>

namespace {
  QFrame* lastAssistant(QWidget* dock) {
    QFrame* card = nullptr;
    for (QFrame* f : dock->findChildren<QFrame*>("chatCardAssistant")) card = f;
    return card;
  }

  QStringList projectNames(const std::vector<stencil::gui::Project>& list) {
    QStringList out;
    for (const auto& p : list) out << QString::fromStdString(p.meta.name);
    return out;
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void chatReplyPicturesShowOnTheBubbleOnly() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    const QString pic = pngBase64(40, 30, Qt::blue);
    mock.response = picturedReply("{\"version\":1,\"reply\":\"here it is\",\"actions\":[]}",
                                  {pic, QStringLiteral("R0lGODlhAQABAAAAACw=")});
    auto* dock = openChatDock(win);
    QVERIFY(dock);
    win.chatSession->onChatSend("draw a cat");
    QTRY_VERIFY(!dock->isBusy());
    QFrame* card = lastAssistant(dock);
    QVERIFY(card);
    const auto views = card->findChildren<QWidget*>("chatReplyPicture");
    QCOMPARE(views.size(), 1);
    QCOMPARE(card->findChildren<QPushButton*>("chatPictureOpen").size(), 1);
    QCOMPARE(card->findChildren<QPushButton*>("chatPictureSave").size(), 1);
    QCOMPARE(card->findChild<QPushButton*>("chatPictureOpen")->text(), QStringLiteral("Open && replace"));
    settleLayout(dock, 150);
    QVERIFY2(views[0]->width() > 40 && qAbs(views[0]->height() - views[0]->width() * 30 / 40) <= 1,
             "the picture takes the bubble's width with its aspect kept");
    const QString shown = displayedCards(dock).join('\n');
    QVERIFY2(shown.contains("here it is\n⚠ 1 picture from the model was dropped (unsupported or too large)"),
             qPrintable(shown));
    // §14.2: no connection → Download picture and two plain save rows directly above the rest.
    const QStringList rows = menuRows(card, views[0]);
    QVERIFY2(rows.mid(0, 5) == (QStringList{"Download picture", "Save image as project", "Save image as project and open",
                                            "Copy message", "Insert into prompt"}),
             qPrintable(rows.join(" | ")));
    // §14.4: the history, the saved doc and the shared rows carry the text alone.
    for (const auto& m : win.chatSession->chatHistory) QVERIFY(m.role != "assistant" || m.images.isEmpty());
    const QByteArray doc = QJsonDocument(win.chatSession->buildActiveChatDoc()).toJson(QJsonDocument::Compact);
    QVERIFY2(!doc.contains(pic.left(40).toLatin1()), "the saved chat doc carries the picture");
    for (const auto& row : win.chatSession->sharedRows()) QVERIFY2(row.images.isEmpty(), "a shared row carries a picture");
    beat();
  }

  void chatPictureOnlyReplyHasNoBlankWords() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    mock.response = picturedReply(QString(), {pngBase64(20, 20, Qt::green)});
    auto* dock = openChatDock(win);
    QVERIFY(dock);
    win.chatSession->onChatSend("just a picture");
    QTRY_VERIFY(!dock->isBusy());
    QFrame* card = lastAssistant(dock);
    QVERIFY(card);
    QCOMPARE(card->findChildren<QWidget*>("chatReplyPicture").size(), 1);
    for (QLabel* l : card->findChildren<QLabel*>())
      if (l->property("chatRole").isValid()) QVERIFY2(l->isHidden(), "an empty body line shows above the picture");
    const QStringList rows = menuRows(card, card->findChild<QWidget*>("chatReplyPicture"));
    QVERIFY2(rows.contains("Save image as project") && !rows.contains("Copy message"), qPrintable(rows.join(" | ")));
    beat();
  }

  // Save a copy: a new local project named by §14.3, not opened; Open & replace with nothing open opens one,
  // then replaces that project's picture in place (its id and name kept).
  void chatPictureButtonsSaveAndReplace() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    mock.response = picturedReply("{\"version\":1,\"reply\":\"one\",\"actions\":[]}", {pngBase64(48, 32, Qt::red)});
    auto* dock = openChatDock(win);
    QVERIFY(dock);
    win.chatSession->onChatSend("make one");
    QTRY_VERIFY(!dock->isBusy());
    QFrame* card = lastAssistant(dock);
    QVERIFY(card);
    const QStringList before = projectNames(win.projectHost.projectList);
    const QString first = stencil::llm::freeGeneratedName("Generated image", before);
    card->findChild<QPushButton*>("chatPictureSave")->click();
    QTRY_VERIFY(projectNames(win.projectHost.projectList).contains(first));
    QVERIFY2(win.projectHost.activeProjectId.isEmpty() && !win.canvas->hasImage(), "Save a copy opened the picture");

    const QString second = stencil::llm::freeGeneratedName("Generated image", projectNames(win.projectHost.projectList));
    card->findChild<QPushButton*>("chatPictureOpen")->click();
    QTRY_VERIFY(win.canvas->hasImage());
    QTRY_COMPARE(win.projectHost.activeProjectName(), second);
    const QString id = win.projectHost.activeProjectId;

    mock.response = picturedReply("{\"version\":1,\"reply\":\"two\",\"actions\":[]}", {pngBase64(30, 60, Qt::yellow)});
    win.chatSession->onChatSend("another");
    QTRY_VERIFY(!dock->isBusy());
    lastAssistant(dock)->findChild<QPushButton*>("chatPictureOpen")->click();
    QTRY_COMPARE(win.canvas->getOriginalImage().size(), QSize(30, 60));
    QCOMPARE(win.projectHost.activeProjectId, id);
    QCOMPARE(win.projectHost.activeProjectName(), second);

    // A copy of what is open is named after it and records where it came from.
    const QString third = stencil::llm::freeGeneratedName(second + " (generated)", projectNames(win.projectHost.projectList));
    lastAssistant(dock)->findChild<QPushButton*>("chatPictureSave")->click();
    QTRY_VERIFY(projectNames(win.projectHost.projectList).contains(third));
    for (const auto& p : win.projectHost.projectList)
      if (QString::fromStdString(p.meta.name) == third)
        QCOMPARE(QString::fromStdString(p.meta.description), QStringLiteral("Generated from \"%1\"").arg(second));
    QCOMPARE(win.projectHost.activeProjectId, id);
    beat();
  }

  // A theme change after the reply landed recolours its menu's glyphs: the ink is read at each open.
  void chatPictureMenuInkFollowsTheTheme() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    mock.response = picturedReply("{\"version\":1,\"reply\":\"ink\",\"actions\":[]}", {pngBase64(40, 30, Qt::blue)});
    auto* dock = openChatDock(win);
    QVERIFY(dock);
    win.chatSession->onChatSend("draw");
    QTRY_VERIFY(!dock->isBusy());
    QFrame* card = lastAssistant(dock);
    QVERIFY(card);
    QWidget* view = card->findChild<QWidget*>("chatReplyPicture");
    const auto ink = [card, view] {
      QList<QColor> rows;
      withCardMenu(card, view, [&rows](QMenu* m) { for (QAction* a : m->actions()) rows << glyphInk(a->icon()); });
      return rows;
    };
    const QList<QColor> before = ink();
    win.parts.theme.toggleTheme();
    settleLayout(dock, 150);
    const QList<QColor> after = ink();
    QCOMPARE(after.size(), before.size());
    for (int i = 0; i < after.size(); ++i)
      QVERIFY2(after[i] != before[i], qPrintable(QStringLiteral("row %1 kept the old theme's ink %2").arg(i).arg(after[i].name())));
    beat();
  }

  // Skins default through vice, light and dark: the pictured reply keeps its card and its picture, and the menu
  // opens over it; each is drawn into STENCIL_PICTURE_SHOTS when set (the bubble wears the chat's own styles).
  void chatReplyPicturesInEverySkin() {
    const QString dir = qEnvironmentVariable("STENCIL_PICTURE_SHOTS");
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 900));
    MockChatTransport mock;
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    const QByteArray clip = stencil::testsupport::animatedGif(QSize(160, 100), {QColor(46, 34, 102), QColor(236, 116, 64)}, {50, 50});
    mock.response = picturedReply("{\"version\":1,\"reply\":\"Here is a sunset scene.\",\"actions\":[]}",
                                  {sunsetBase64(320, 200), QString::fromLatin1(clip.toBase64()),
                                   QStringLiteral("R0lGODlhAQABAAAAACw=")});
    auto* dock = openChatDock(win);
    QVERIFY(dock);
    win.chatSession->onChatSend("draw a sunset");
    QTRY_VERIFY(!dock->isBusy());
    using Skin = stencil::support::Skin;
    for (int s = int(Skin::DEFAULT); s <= int(Skin::VICE); ++s) {
      const Skin skin = Skin(s);
      if (skin != Skin::DEFAULT) win.parts.theme.toggleSkin(skin);
      for (int pass = 0; pass < 2; ++pass) {
        settleLayout(dock, 300);
        QFrame* card = lastAssistant(dock);
        QVERIFY(card);
        QVERIFY2(card->findChild<QWidget*>("chatReplyPicture"), qPrintable(QStringLiteral("skin %1 lost the picture").arg(s)));
        const QImage shot = dockWithMenu(dock, card, card->findChild<QWidget*>("chatReplyPicture"));
        QVERIFY(!shot.isNull());
        if (!dir.isEmpty()) shot.save(QStringLiteral("%1/skin%2-%3.png").arg(dir).arg(s).arg(pass));
        win.parts.theme.toggleTheme();
      }
      if (skin != Skin::DEFAULT) win.parts.theme.toggleSkin(skin);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatReplyPictures.gui.moc"
