#include "ConsoleHostParts.hpp"
#include "ChatSessionController.hpp"
#include "SessionKey.hpp"

// The assistant's words: its provider, url, model and key, a prompt sent to it, and the server sync.
// Browser twin: the facade calls in js/console/shell/handlersSession.js.

namespace stencil::gui {

  namespace {
    QString orDefault(const QString& v, const char* fallback) { return v.isEmpty() ? QString::fromLatin1(fallback) : v; }
  }  // namespace

  QStringList ConsoleHost::llm(const QString& key, const QString& value, QString* err) {
    const QString k = key.toLower();
    const auto label = [this](const QString& name) {
      if (name == QLatin1String("provider")) return QStringLiteral("provider: ") + orDefault(hooks.settings->llmProvider, "(unset)");
      if (name == QLatin1String("url")) return QStringLiteral("url: ") + orDefault(hooks.settings->llmBaseUrl, "(unset)");
      if (name == QLatin1String("model")) return QStringLiteral("model: ") + orDefault(hooks.settings->llmModel, "(unset)");
      const bool anthropic = hooks.settings->llmProvider == QLatin1String("anthropic");
      const bool set = anthropic ? !llm::SessionKey::instance().key().isEmpty() : !hooks.settings->llmApiKey.isEmpty();
      return QStringLiteral("key: ") + QString::fromLatin1(set ? (anthropic ? "(set, hidden)" : "(set)") : "(unset)");
    };
    if (k.isEmpty()) return {label(QStringLiteral("provider")), label(QStringLiteral("url")), label(QStringLiteral("model"))};
    static const QStringList KEYS{QStringLiteral("provider"), QStringLiteral("url"), QStringLiteral("model"), QStringLiteral("key")};
    if (!KEYS.contains(k)) {
      *err = QStringLiteral("llm takes 'provider | url | model | key <value>'");
      return {};
    }
    if (value.isEmpty()) return {label(k)};
    // While a paired host shares its assistant, this editor's own settings are not changed from here either (§6c).
    if (const QString lock = hooks.chat() ? hooks.chat()->assistantLock() : QString(); !lock.isEmpty()) {
      *err = lock;
      return {};
    }
    // An Anthropic key is a session key (llm-providers.md section 5): in memory, never in the settings file.
    if (k == QLatin1String("key") && hooks.settings->llmProvider == QLatin1String("anthropic")) {
      if (value.compare(QLatin1String("forget"), Qt::CaseInsensitive) == 0) llm::SessionKey::instance().forget();
      else llm::SessionKey::instance().hold(value);
      return {label(k)};
    }
    Settings s = *hooks.settings;
    (k == QLatin1String("provider") ? s.llmProvider : k == QLatin1String("url") ? s.llmBaseUrl
     : k == QLatin1String("model") ? s.llmModel : s.llmApiKey) =
        k == QLatin1String("key") && value.compare(QLatin1String("forget"), Qt::CaseInsensitive) == 0 ? QString() : value;
    hooks.applySettings(s, true);
    return {k + QStringLiteral(" set")};
  }

  QString ConsoleHost::prompt(const QString& text) {
    if (!hooks.chat()) return QStringLiteral("there is no assistant here");
    hooks.chat()->onChatSend(text);
    return {};
  }

  bool ConsoleHost::syncToServer() const { return hooks.settings->syncToServer; }
  void ConsoleHost::setSyncToServer(bool on) {
    Settings s = *hooks.settings;
    s.syncToServer = on;
    hooks.applySettings(s, true);
  }

}  // namespace stencil::gui
