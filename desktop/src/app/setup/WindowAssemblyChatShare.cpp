// MainWindow construction: the chat shared across a pairing (pair §6c), after the actions. Order is pinned; see
// WindowAssembly.cpp.
#include "AssistantSettingsDialog.hpp"
#include "ChatShare.hpp"
#include "MainWindow.hpp"
#include "PairController.hpp"
#include "RemoteSession.hpp"
#include "WindowAssembly.hpp"
#include "tipContent.hpp"
#include <QSysInfo>
#include <QToolButton>

namespace stencil::gui {

  void WindowAssembly::setupChatShare() {
    // §6c: one chat for the host and its guests; and a viewer guest's own assistant changes nothing (§6b).
    if (w.chatSession && w.chatDock)
      new ChatShare(w.pairing.get(), w.chatSession.get(), w.chatDock, ChatShare::Hooks{
          [this] { return w.pairing && w.pairing->viewing(w.remote.session->getLink().address); },
          [] { return stencil::net::pair::deviceName(QSysInfo::machineHostName()); },
          [this] { return w.settings.llmProvider != QLatin1String("none"); },
          [this](const QString& why) {
            // `why` '' frees the assistant's settings; otherwise they grey with it as the reason.
            w.acts.assistantSettings->setEnabled(why.isEmpty());
            w.acts.assistantSettings->setStatusTip(why);
            if (auto* gear = w.chatDock->findChild<QToolButton*>(QStringLiteral("chatGear"))) gear->setEnabled(why.isEmpty());
            for (QAction* a : w.chatDock->findChildren<QAction*>(QStringLiteral("chatMoreSettings"))) {
              a->setEnabled(why.isEmpty());
              setPlainToolTip(a, why);   // `why` names the host, a peer's own words
            }
            if (!why.isEmpty()) for (auto* open : w.findChildren<AssistantSettingsDialog*>()) open->reject();   // its edits are not this editor's now
          },
          [this] { return w.pairing && w.pairing->hosting(w.remote.session->getLink().address); }}, &w);
  }

}  // namespace stencil::gui
