// The assistant shots over the Siamese: the real model behind a server's proxy when the run
// asks for one (see main), else the canned plan through the real client — either way the canvas
// really changes. Docked on the left, then floating over the window.
#include "captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "ChatDock.hpp"
#include "LlmClient.hpp"
#include "replyClip.hpp"
#include "../src/app/chat/session/ChatSessionController.hpp"
#include <QFile>
#include <QJsonArray>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTimer>
#include <QWindow>
#include <QtTest/QTest>

using namespace stencil::gui;

namespace {
  // The plan is written for the landscape picture (960x679), opened whole.
  const QString PROMPT = envOr("STENCIL_DOCS_PROMPT",
      "Frame the cat's face with a dashed orange rectangle, warm the picture up with sepia and show me two more takes");
  const QString REAL_PROMPT = envOr("STENCIL_DOCS_REAL_PROMPT",
      "Frame the cat's face with a dashed orange rectangle and warm the picture up with sepia");

  const QString PLAN = envOr("STENCIL_DOCS_PLAN", R"({"version":1,"reply":"Framed the cat's face with a dashed orange rectangle and warmed the picture with sepia. Two more takes: one turned a quarter right, one in black and white.","actions":[{"op":"filter","mode":"sepia"},{"op":"layout","lines":[{"points":[{"x":225,"y":135},{"x":735,"y":135},{"x":735,"y":565},{"x":225,"y":565},{"x":225,"y":135}],"color":"#f97316","thickness":5,"pointSize":4,"style":"dashed","locked":false,"fillColor":"transparent"}]}],"variants":[{"label":"rotated","actions":[{"op":"rotate","dir":"right"}]},{"label":"black & white","actions":[{"op":"filter","mode":"bw"}]}]})");;

  // Canned ollama-shaped reply, the seam LlmClient.headless.cpp and the chat GUI suites use.
  struct CannedTransport : stencil::llm::LlmTransport {
    void postJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&, const QByteArray&,
                  std::function<void(int, QByteArray, QString)> cb) override {
      // Answered on the next turn of the loop, as a real reply is: a synchronous answer lands
      // before the continuation's "…" card exists, and that card then never clears.
      const QJsonObject wire{{"message", QJsonObject{{"content", PLAN}}}};
      QTimer::singleShot(0, [cb, body = QJsonDocument(wire).toJson(QJsonDocument::Compact)] {
        cb(200, body, QString());
      });
    }
    void getJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&,
                 std::function<void(int, QByteArray, QString)> cb) override {
      cb(200, QByteArrayLiteral("{}"), QString());
    }
  };

  // A chat-only reply carrying the landscape picture and the sample clip, base64 in Ollama's message.images.
  struct PicturesTransport : stencil::llm::LlmTransport {
    void postJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&, const QByteArray&,
                  std::function<void(int, QByteArray, QString)> cb) override {
      const QJsonObject plan{{"version", 1}, {"reply", envOr("STENCIL_DOCS_PICTURES_REPLY",
          "Here is the picture as it stands, and a short clip to go with it.")}, {"actions", QJsonArray()}, {"variants", QJsonArray()}};
      QJsonArray images;
      for (const QString& path : {pictureFile(), qEnvironmentVariable("STENCIL_DOCS_CLIP")}) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) images.append(QString::fromLatin1(f.readAll().toBase64()));
      }
      const QJsonObject wire{{"message", QJsonObject{{"content", QString::fromUtf8(QJsonDocument(plan).toJson(QJsonDocument::Compact))},
                                                     {"images", images}}}};
      QTimer::singleShot(0, [cb, body = QJsonDocument(wire).toJson(QJsonDocument::Compact)] { cb(200, body, QString()); });
    }
    void getJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&,
                 std::function<void(int, QByteArray, QString)> cb) override {
      cb(200, QByteArrayLiteral("{}"), QString());
    }
  };

  // The turn is over when a second card body (the reply) exists and no card is the pending "…".
  bool replied(QWidget* dock) {
    int bodies = 0;
    bool pending = false;
    for (QLabel* l : dock->findChildren<QLabel*>()) {
      const QString b = l->property("chatBody").toString();
      if (b.isEmpty()) continue;
      if (b == QStringLiteral("…")) pending = true; else ++bodies;
    }
    return bodies >= 2 && !pending;
  }
}  // namespace

// A reply that carries a picture and a clip, each in the answer's bubble with its own buttons; the clip decodes only
// on a real screen (config/desktop.json videoShots), and the shot waits for its first frame.
void MainWindowGuiTest::assistantPicturesShot(MainWindow& win) {
  static PicturesTransport pictures;
  useProject(win, "cat", "Cat sketch", subject());
  fit(win);
  std::unique_ptr<stencil::llm::LlmClient> own = std::move(win.parts.chatAppliers.llmClient);
  win.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&pictures);
  win.chatSession->onChatClear();
  ChatDock* chat = win.chatDock;
  win.addDockWidget(Qt::LeftDockWidgetArea, chat, Qt::Horizontal);
  chat->setFloating(false);
  win.acts.chat->setChecked(true);
  waitUntil([chat] { return chat->isVisible(); });
  if (auto* input = chat->findChild<QPlainTextEdit*>("chatInput")) {
    input->setPlainText(envOr("STENCIL_DOCS_PICTURES_PROMPT", "Show me the picture as it is now, and a short clip to go with it"));
    QTest::keyClick(input, Qt::Key_Return);
    const auto framed = [chat] {
      const QList<ReplyClip*> clips = chat->findChildren<ReplyClip*>();
      return !clips.isEmpty() && std::all_of(clips.begin(), clips.end(), [](ReplyClip* c) { return !c->currentFrame().isNull(); });
    };
    if (waitUntil([&] { return replied(chat) && framed(); }, 15000)) {
      pumpFor(600);
      fit(win);
      save("assistant-pictures", &win);
    } else {
      std::printf("  assistant-pictures SKIPPED (%s)\n", replied(chat) ? "the clip showed no frame" : "no reply");
    }
  }
  win.chatSession->onChatClear();
  win.acts.chat->setChecked(false);
  win.parts.chatAppliers.llmClient = std::move(own);
  pumpFor(200);
}

void MainWindowGuiTest::assistantShots(MainWindow& win, const ShotSet& shots) {
  static CannedTransport canned;
  if (shots.has("assistant-pictures")) assistantPicturesShot(win);
  if (!shots.hasAny({QStringLiteral("assistant-docked"), QStringLiteral("assistant-floating")})) return;
  auto* canvas = win.findChild<CanvasWidget*>();
  const QImage cat(pictureFile());
  if (cat.isNull()) { std::printf("  assistant SKIPPED (no picture at %s)\n", qPrintable(pictureFile())); return; }
  // Opened as a fresh window opens it: this path keeps the blank tag the earlier page left.
  win.projectHost.docSource.blankColor.clear();
  win.parts.sourceOpener.openPreviewedImageHere(cat, pictureFile(), QString(), false, false, false, QString());
  waitUntil([canvas, &cat] { return canvas->hasImage() && canvas->getImage().size() == cat.size(); }, 8000);
  fit(win);
  const bool real = win.settings.llmProvider == QLatin1String("stencil-server");
  if (!real) win.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&canned);
  ChatDock* chat = win.chatDock;
  win.addDockWidget(Qt::LeftDockWidgetArea, chat, Qt::Horizontal);   // the edge the app opens it on
  chat->setFloating(false);
  win.acts.chat->setChecked(true);
  waitUntil([chat] { return chat->isVisible(); });
  auto* input = chat->findChild<QPlainTextEdit*>("chatInput");
  if (!input) return;
  input->setPlainText(real ? REAL_PROMPT : PROMPT);
  QTest::keyClick(input, Qt::Key_Return);
  if (!waitUntil([chat] { return replied(chat); }, real ? 150000 : 10000)) {
    std::printf("  assistant: no reply —");
    for (QLabel* l : chat->findChildren<QLabel*>())
      if (!l->property("chatNote").toString().isEmpty()) std::printf(" [%s]", qPrintable(l->property("chatNote").toString()));
    std::printf("\n");
  }
  pumpFor(400);
  fit(win);
  if (shots.has("assistant-docked")) save("assistant-docked", &win);
  // Floating: its own window, over the right of the picture, as a user would leave it.
  if (shots.has("assistant-floating")) {
    chat->setFloating(true);
    chat->resize(400, 600);
    chat->move(win.geometry().topLeft() + QPoint(win.width() - 400 - 40, 150));
    pumpFor(300);
    fit(win);
    saveTops("assistant-floating", &win, {chat});
    chat->setFloating(false);
  }
  win.acts.chat->setChecked(false);
  pumpFor(100);
  // Floated, the dock painted its native window through a backing store of its own; docked, the window's
  // store paints that same window id. The offscreen plugin's clearHash() then dereferences a missing entry
  // when the second store goes (a SIGSEGV in ~ChatDock at teardown), so the hidden dock gets a fresh native
  // window, painted by the window's store alone from here on.
  if (QWindow* native = chat->windowHandle(); native && !chat->isVisible()) native->destroy();
}
