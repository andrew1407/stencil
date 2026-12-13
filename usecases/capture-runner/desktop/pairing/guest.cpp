// The guest's pairing shots under usecases/docs/desktop/img, over the link shots.cpp opened: a viewer's
// window with its editing actions greyed and the Pairing button's tip naming the role, and the host's
// shared assistant chat answering that viewer's message, the cat attached, with nothing changed, as
// tests/app/pair/MainWindow.pairChat{,Pictures}.gui.cpp drive it. The guest is an editor again when done.
#include "../captureShared.hpp"

#include "CanvasWidget.hpp"
#include "ChatDock.hpp"
#include "LlmClient.hpp"
#include "pair/PairController.hpp"
#include "../src/app/chat/session/ChatSessionController.hpp"
#include "../src/support/tip/AppTooltip.hpp"

#include <QHelpEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QToolButton>
#include <QtTest/QTest>

using namespace stencil::gui;

namespace {
  const QString PROMPT = envOr("STENCIL_DOCS_PAIR_PROMPT", "Turn the picture a quarter to the left");
  const QString PLAN = envOr("STENCIL_DOCS_PAIR_PLAN",
      R"({"version":1,"reply":"Turned the picture a quarter to the left.","actions":[{"op":"rotate","dir":"left"}],"variants":[]})");

  // The host's assistant, answering on the loop's next turn as captureAssistant.cpp's does.
  struct CannedTransport : stencil::llm::LlmTransport {
    void postJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&, const QByteArray&,
                  std::function<void(int, QByteArray, QString)> cb) override {
      const QJsonObject wire{{"message", QJsonObject{{"content", PLAN}}}};
      QTimer::singleShot(0, [cb, body = QJsonDocument(wire).toJson(QJsonDocument::Compact)] { cb(200, body, QString()); });
    }
    void getJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&,
                 std::function<void(int, QByteArray, QString)> cb) override {
      cb(200, QByteArrayLiteral("{}"), QString());
    }
  };

  bool says(QWidget* dock, const QString& words) {
    for (QLabel* l : dock->findChildren<QLabel*>())
      if (l->property("chatBody").toString().contains(words)) return true;
    return false;
  }

  QToolButton* buttonOf(QWidget& win, QAction* act) {
    for (QToolButton* b : win.findChildren<QToolButton*>())
      if (b->defaultAction() == act && b->isVisible()) return b;
    return nullptr;
  }
}  // namespace

void MainWindowGuiTest::pairGuestShots(MainWindow& host, MainWindow& guest, const ShotSet& shots) {
  if (!shots.hasAny({"pair-viewer", "pair-chat"})) return;
  const QList<stencil::net::pair::PairHost::GuestView> peers = host.pairing->session()->peers();
  if (peers.isEmpty() || !host.pairing->setGuestAccess(peers.first().id, QStringLiteral("view"))) {
    std::printf("  pair guest shots SKIPPED (no guest to make a viewer)\n");
    return;
  }
  const int id = peers.first().id;
  waitUntil([&] { return guest.pairing->state().access == QLatin1String("view")
                         && !guest.acts.crop->isEnabled(); }, 8000);
  guest.resize(host.size());
  pumpFor(300);
  fit(guest);

  // A synthetic help event: a cursor warp raises no tooltip on cocoa nor offscreen.
  if (QToolButton* btn = shots.has("pair-viewer") ? buttonOf(guest, guest.acts.pair) : nullptr) {
    const QPoint local = btn->rect().center();
    QHelpEvent ev(QEvent::ToolTip, local, btn->mapToGlobal(local));
    QApplication::sendEvent(btn, &ev);
    AppTooltip* tip = appTooltip();
    if (waitUntil([tip] { return tip->isVisible(); }, 3000)) {
      pumpFor(AppTooltip::DUST_IN_MS + 300);
      saveTops("pair-viewer", &guest, {tip});
    } else {
      std::printf("  pair-viewer SKIPPED (no tooltip)\n");
    }
    tip->dropTip();
  }

  if (shots.has("pair-chat")) {
    static CannedTransport canned;
    std::unique_ptr<stencil::llm::LlmClient> own = std::move(host.parts.chatAppliers.llmClient);
    host.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&canned);
    host.chatSession->onChatClear();
    for (MainWindow* w : {&host, &guest}) {
      w->addDockWidget(Qt::LeftDockWidgetArea, w->chatDock, Qt::Horizontal);
      w->chatDock->setFloating(false);
      w->acts.chat->setChecked(true);
      waitUntil([w] { return w->chatDock->isVisible(); });
    }
    host.pairing->setChatShare(true);
    waitUntil([&] { return guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false); }, 8000);
    if (auto* input = guest.chatDock->findChild<QPlainTextEdit*>("chatInput")) {
      guest.chatDock->addAttachmentImage(QImage(pictureFile()), QStringLiteral("siamese.png"));   // goes with the words (§6c)
      input->setPlainText(PROMPT);
      QTest::keyClick(input, Qt::Key_Return);
      if (waitUntil([&] { return says(guest.chatDock, QStringLiteral("so nothing was changed")); }, 10000)) {
        pumpFor(500);
        fit(guest);
        save("pair-chat", &guest);
      } else {
        std::printf("  pair-chat SKIPPED (no answer reached the guest)\n");
      }
    }
    host.pairing->setChatShare(false);
    for (MainWindow* w : {&host, &guest}) w->acts.chat->setChecked(false);
    host.parts.chatAppliers.llmClient = std::move(own);
    pumpFor(300);
  }
  host.pairing->setGuestAccess(id, QStringLiteral("edit"));
  waitUntil([&] { return guest.pairing->state().access == QLatin1String("edit"); }, 8000);
  pumpFor(200);
}
