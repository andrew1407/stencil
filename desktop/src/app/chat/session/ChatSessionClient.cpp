#include "ChatSessionController.hpp"
#include "mainWindowChatParts.hpp"
#include "CanvasWidget.hpp"
#include "ChatMenuPanel.hpp"
#include "opRegistry.hpp"   // promptText() — the §4 canon
#include "ServerClient.hpp"

#include <QRegularExpression>

// The provider-status probe both chat views show, the system suffix and the §7 history bound.

namespace stencil::gui {

  namespace {
    QString hostName(const ChatSessionController::SharedAssistant& shared) {
      return shared.host.isEmpty() ? QStringLiteral("The host") : shared.host;
    }

    // The URL the assistant talks to: the normalized server for stencil-server, else the configured base.
    QString llmUrlOf(const llm::LlmSettings& cfg) {
      return cfg.provider == QLatin1String("stencil-server")
                 ? (cfg.serverUrl.isEmpty() ? QStringLiteral("(no server configured)")
                                            : stencil::net::ServerClient::normalizeBase(cfg.serverUrl))
                 : cfg.baseUrl;
    }
    // A probe's Status row and the foot lines before the click hint.
    void probeStatus(const llm::LlmProbeResult& r, const llm::LlmSettings& cfg, const QString& url, QString& statusHtml,
                     QStringList& foot) {
      if (r.ok) {
        statusHtml = tipColored(
            TIP_OK_COLOR, r.detail.isEmpty()
                             ? QStringLiteral("Connected")
                             : QStringLiteral("Connected — %1").arg(r.detail));
      } else {
        statusHtml = tipColored(
            TIP_ERROR_COLOR,
            r.detail.isEmpty() ? QStringLiteral("Unreachable") : r.detail);
        foot << QStringLiteral("No LLM reachable%1 — %2configure another provider.")
                    .arg(url.isEmpty() ? QString() : QStringLiteral(" at %1").arg(url),
                         cfg.provider == QLatin1String("ollama")
                             ? QStringLiteral("start Ollama or ")
                             : QString());
      }
    }
    // Probe cache key (browser chatSession cacheProbe parity): the effective settings, the key only as present.
    QString probeKeyOf(const llm::LlmSettings& cfg) {
      return QStringList{cfg.provider, cfg.baseUrl, cfg.model, cfg.serverUrl,
                         cfg.apiKey.isEmpty() ? QString() : QStringLiteral("keyed")}
          .join(QLatin1Char('|'));
    }
  }  // namespace

  void ChatSessionController::refreshLlmStatus() {
    if (!chatDock || showSharedStatus()) return;
    const llm::LlmSettings cfg = h.llmSettings();
    const QString clickHint = QStringLiteral("Click to configure the assistant");
    // "assistant off" (§5): nothing probed or sent; only the Provider + Status rows (browser gearStatusRows parity).
    if (cfg.provider == QLatin1String("none")) {
      const QString rows =
          tipRow(QStringLiteral("Provider"), tipValue(QStringLiteral("None (turned off)"))) +
          tipRow(QStringLiteral("Status"),
                 tipColored(TIP_ERROR_COLOR,
                            QStringLiteral("Assistant turned off — nothing is sent anywhere")));
      chatMirrorProviderStatus(tipPanel(rows, {clickHint}),
                               ChatDock::ProviderStatus::UNREACHABLE);
      if (ownProbed) ownProbed(false);
      return;
    }
    const QString named = llm::llmProviderDisplayName(cfg.provider);   // the providers.json canon
    const QString provider = named.isEmpty() ? QStringLiteral("Ollama") : named;
    const QString url = llmUrlOf(cfg);
    QString endpoint = url;  // Endpoint row drops the scheme (browser parity)
    endpoint.remove(QRegularExpression(QStringLiteral("^https?://"), QRegularExpression::CaseInsensitiveOption));
    // The desktop rendering of the browser's gearStatusRows / gearTipFootText (chat/panel.js).
    const auto tooltip = [provider, endpoint](const QString& model, const QString& statusHtml,
                                              const QStringList& foot) {
      QString rows = tipRow(QStringLiteral("Provider"), tipValue(provider));
      if (!endpoint.isEmpty()) rows += tipRow(QStringLiteral("Endpoint"), tipValue(endpoint));
      rows += tipRow(QStringLiteral("Model"),
                     tipValue(model.isEmpty() ? QStringLiteral("server default") : model));
      rows += tipRow(QStringLiteral("Status"), statusHtml);
      return tipPanel(rows, foot);
    };
    const QString checking =
        tipColored(TIP_CONNECTING_COLOR, QStringLiteral("Checking the configured LLM…"));
    chatMirrorProviderStatus(tooltip(cfg.model, checking, {clickHint}),
                             ChatDock::ProviderStatus::UNKNOWN);
    // Probe only while SOMETHING shows the result.
    if (!chatDock->isVisible() && !chatMenuPanel) return;
    h.ensureClient();
    QPointer<ChatSessionController> self(this);
    const auto applyProbe = [self, tooltip, cfg, url,
                             clickHint](const llm::LlmProbeResult& r) {
      if (!self || !self->chatDock || self->ownProbeTaken(r.ok)) return;
      const QString model = !r.model.isEmpty() ? r.model : cfg.model;
      QString statusHtml;
      QStringList foot;
      probeStatus(r, cfg, url, statusHtml, foot);
      foot << clickHint;
      self->chatMirrorProviderStatus(tooltip(model, statusHtml, foot),
                                     r.ok ? ChatDock::ProviderStatus::OK
                                          : ChatDock::ProviderStatus::UNREACHABLE);
    };
    // Probe cache within a TTL (browser chatSession cacheProbe parity), keyed by the effective settings.
    const QString probeKey = probeKeyOf(cfg);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (probeKey == llmProbeKey && now - llmProbeAt <= LLM_PROBE_TTL_MS) {
      applyProbe(llmProbeCache);
      return;
    }
    llmClient->probe(cfg, [self, probeKey, applyProbe](llm::LlmProbeResult r) {
      if (!self) return;
      self->llmProbeKey = probeKey;
      self->llmProbeAt = QDateTime::currentMSecsSinceEpoch();
      self->llmProbeCache = r;
      applyProbe(r);
    });
  }

  QString ChatSessionController::chatSystemSuffix() const {
    // Wording from llm/systemPrompt.json contextSuffix*.
    const auto tpl = [](const char* key) { return llm::promptText(QLatin1String(key)); };
    QStringList parts;
    parts << (canvas->hasImage() ? tpl("contextSuffixImage")
                                        .arg(canvas->imageWidth())
                                        .arg(canvas->imageHeight())
                                  : tpl("contextSuffixNoImage"));
    if (!chatVideoPath.isEmpty())
      parts << (chatVideoFrames > 0 ? tpl("contextSuffixVideoFrames").arg(chatVideoFrames)
                                     : tpl("contextSuffixVideo"));
    return parts.join(QLatin1Char(' '));
  }

  QVector<llm::ChatMessage> ChatSessionController::wireChatMessages() const {
    // The most recent 32, with the §7 image replay rule: the current turn keeps its images, one earlier image survives.
    // A guest's turn (contracts/pair §6c) replays no earlier picture: those are the host's.
    QVector<llm::ChatMessage> wire = chatHistory;
    trimPriorImages(wire, wire.size() - 1);
    if (chatPeerTurn)
      for (qsizetype i = 0; i + 1 < wire.size(); ++i) wire[i].images.clear();
    return wire;
  }

  void ChatSessionController::pushChatHistory(const llm::ChatMessage& m) {
    // Drop prior images to what §7 would send anyway; wire output is unchanged.
    if (!m.images.isEmpty()) trimPriorImages(chatHistory, chatHistory.size());
    chatHistory.append(m);
    while (chatHistory.size() > CHAT_HISTORY_BOUND) chatHistory.removeFirst();
  }

  QString ChatSessionController::assistantLock() const {
    if (!sharedAssistant) return QString();
    const QString host = hostName(*sharedAssistant);
    return QStringLiteral("%1 shares its assistant chat, so its assistant answers here — the settings are the host's until it stops").arg(host);
  }

  // A paired host's assistant answering here (contracts/pair §6c): whose it is and whether it is connected.
  bool ChatSessionController::showSharedStatus() {
    if (!sharedAssistant) return false;
    const QString host = hostName(*sharedAssistant);
    const std::optional<bool> ok = sharedAssistant->ok;
    const QString rows =
        tipRow(QStringLiteral("Assistant"), tipValue(QStringLiteral("%1's — shared over the pairing").arg(host))) +
        tipRow(QStringLiteral("Status"), !ok ? tipColored(TIP_CONNECTING_COLOR, QStringLiteral("Waiting for the host to say…"))
                                         : *ok ? tipColored(TIP_OK_COLOR, QStringLiteral("Connected"))
                                               : tipColored(TIP_ERROR_COLOR, QStringLiteral("The host's assistant is not connected")));
    chatMirrorProviderStatus(tipPanel(rows, {QStringLiteral("The host's assistant answers here — its settings are the host's until it stops sharing")}),
                             !ok ? ChatDock::ProviderStatus::UNKNOWN : *ok ? ChatDock::ProviderStatus::OK : ChatDock::ProviderStatus::UNREACHABLE);
    return true;
  }

  // This editor's own probe: a sharing host tells its guests; true when the host's assistant shows instead.
  bool ChatSessionController::ownProbeTaken(bool ok) {
    if (ownProbed) ownProbed(ok);
    return sharedAssistant.has_value();
  }

  void ChatSessionController::sendChatTurn(bool hadImages, bool edgeMapRides, const QString& llmKey) {
    QPointer<ChatSessionController> self(this);
    // §7 edge map: WIRE copy only, never chatHistory — never replayed or persisted.
    QVector<llm::ChatMessage> wire = wireChatMessages();
    QString suffix = chatSystemSuffix();
    if (edgeMapRides) {
      wire.last().images.insert(1, chatEdgeMapEncoded);
      suffix += QLatin1Char(' ') + QString::fromUtf8(EDGE_MAP_SUFFIX);
    }
    llmClient->chat(h.llmSettings(), wire, suffix,
                     [self, hadImages, llmKey](llm::LlmReply reply) {
                       if (!self) return;  // window closed while in flight
                       // Text-only model rejected the images: strip them from the history, remember the model, retry ONCE.
                       if (!reply.ok && hadImages && !self->chatStopRequested &&
                           reply.error.contains(QLatin1String("multimodal"), Qt::CaseInsensitive)) {
                         self->chatTextOnlyKey = llmKey;
                         for (auto& m : self->chatHistory) m.images.clear();
                         self->chatNote(QStringLiteral(
                             "This model is text-only — the image was not sent; retrying without it. "
                             "Pick a vision model to chat about the picture itself."));
                         self->llmClient->chat(
                             self->h.llmSettings(), self->wireChatMessages(),
                             self->chatSystemSuffix(), [self](llm::LlmReply retry) {
                               if (!self) return;
                               self->chatDock->setBusy(false);
                               self->chatMirrorBusy(false);
                               self->onChatReply(retry);
                             });
                         return;
                       }
                       self->chatDock->setBusy(false);
                       self->chatMirrorBusy(false);
                       self->onChatReply(reply);
                     });
  }

}  // namespace stencil::gui
