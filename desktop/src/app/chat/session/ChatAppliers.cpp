#include "SharedState.hpp"
#include "ChatAppliers.hpp"
#include "LlmClient.hpp"
#include "SessionKey.hpp"
#include "QtLlmTransport.hpp"
#include "ServerClient.hpp"
#include "ChatSessionController.hpp"
#include "RemoteSession.hpp"
#include "PairTarget.hpp"
#include "ProjectHost.hpp"
#include "RemoteState.hpp"
#include "connectionStore.hpp"
#include "fileStore.hpp"

#include <QJsonDocument>

// The window's side of the assistant (llm-contract.md): its LlmClient and the settings it runs
// with, both derived from the window's Settings and live connections, and where the §12 chat doc
// is filed — the linked server project's "chat" file, else the active local project.

namespace stencil::gui {

  ChatAppliers::ChatAppliers(Hooks hooks) : hooks(std::move(hooks)) {}
  ChatAppliers::~ChatAppliers() = default;

  void ChatAppliers::ensureLlmClient() {
    if (llmClient) return;
    llmTransport = new llm::QtLlmTransport(hooks.window);
    llmClient = std::make_unique<llm::LlmClient>(llmTransport);
    // Prefer the LIVE connection's token (it may have been re-issued); fall back to the persisted one.
    llmClient->setServerTokenResolver([this](const QString& url) -> QString {
      if (stencil::net::ServerClient::isPairAddress(url)) return QString();   // a pairing's token stays in it
      if (hooks.remote->conns())
        if (auto* c = hooks.remote->conns()->find(url)) return c->getToken();
      return llm::LlmClient::savedServerToken(url);
    });
  }

  llm::LlmSettings ChatAppliers::currentLlmSettings() const {
    llm::LlmSettings cfg;
    cfg.provider = hooks.settings->llmProvider;
    cfg.baseUrl = hooks.settings->llmBaseUrl.isEmpty() ? llm::defaultLlmBaseUrl(cfg.provider)
                                                 : hooks.settings->llmBaseUrl;
    cfg.model = hooks.settings->llmModel;
    // anthropic reads the session key, never a stored one; an expired key is dropped by this read.
    cfg.apiKey = cfg.provider == QLatin1String("anthropic") ? llm::SessionKey::instance().key()
                                                            : hooks.settings->llmApiKey;
    cfg.serverUrl = hooks.settings->llmServerUrl;
    // Contract §5: an empty serverUrl means the first configured connection — live first, then saved.
    if (cfg.provider == QLatin1String("stencil-server") && cfg.serverUrl.isEmpty()) {
      const QStringList live = pairTarget::serverUrls(hooks.remote->conns() ? hooks.remote->conns()->urls() : QStringList());   // contracts/pair §7
      if (!live.isEmpty()) {
        cfg.serverUrl = live.first();
      } else {
        const auto saved = stencil::net::connectionStore::loadSavedServers();
        if (!saved.isEmpty()) cfg.serverUrl = saved.first().url;
      }
    }
    return cfg;
  }

  void ChatAppliers::persistActiveChat() {
    if (!hooks.settings->saveChatsWithProject || hooks.projects->incognito) return;
    const QJsonObject doc = hooks.chat()->buildActiveChatDoc();
    const auto& link = hooks.remote->session->getLink();
    if (!link.address.isEmpty()) {
      // Server-linked: the chat lives on the server (kind "chat", §9). Fire-and-forget; a failed push costs only the server copy.
      if (auto* c = hooks.remote->conns() ? hooks.remote->conns()->find(link.address) : nullptr) {
        if (doc.isEmpty())
          c->deleteFileAsync(link.id, QStringLiteral("chat"), [](bool) {});
        else
          c->uploadFileAsync(link.id, QStringLiteral("chat"),
                             QJsonDocument(doc).toJson(QJsonDocument::Compact),
                             QStringLiteral("json"), 0, 0, [](bool) {});
      }
      return;
    }
    if (hooks.projects->activeProjectId.isEmpty()) return;  // temporary editor — nowhere to file it
    Project* pr = hooks.projects->findProject(hooks.projects->activeProjectId.toStdString());
    if (!pr) return;
    pr->chat = doc;
    SharedState::instance().saveProjects(hooks.window);
  }

  void ChatAppliers::clearPersistedChat() {
    if (!hooks.settings->saveChatsWithProject || hooks.projects->incognito) return;
    const auto& link = hooks.remote->session->getLink();
    if (!link.address.isEmpty()) {
      if (auto* c = hooks.remote->conns() ? hooks.remote->conns()->find(link.address) : nullptr)
        c->deleteFileAsync(link.id, QStringLiteral("chat"), [](bool) {});
      return;
    }
    if (hooks.projects->activeProjectId.isEmpty()) return;
    Project* pr = hooks.projects->findProject(hooks.projects->activeProjectId.toStdString());
    if (!pr || pr->chat.isEmpty()) return;
    pr->chat = QJsonObject();
    SharedState::instance().saveProjects(hooks.window);
  }

}  // namespace stencil::gui
