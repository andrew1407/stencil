#pragma once
// The provider wire helpers — endpoint tags, failure replies and text sanitising — private to the LlmClient*.cpp TUs.
#include "LlmClient.hpp"
#include "ServerClient.hpp"
#include "httpStatus.hpp"
#include "replyImages.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QString>

namespace stencil::llm {


  inline QString trimSlash(QString url) {
    while (url.endsWith(QLatin1Char('/'))) url.chop(1);
    return url;
  }

  // The provider's providers.json `chatPath`, the tail its chat POST goes to (llm-providers.md §6).
  inline QString chatPathOf(const QString& provider) {
    return providerCanonEntry(provider).value(QStringLiteral("chatPath")).toString();
  }

  inline LlmReply failReply(LlmFailure kind, const QString& msg) {
    LlmReply r;
    r.failure = kind;
    r.error = msg;
    return r;
  }

  // Browser chatSession.unreachableText parity: every surface speaks the same
  // error voice — "<provider label> at <host>", host with the scheme dropped.
  inline QString endpointTag(const QString& provider, const QString& url) {
    QString label = llmProviderDisplayName(provider);  // providers.json canon
    if (label.isEmpty()) label = provider;
    QString host = url;
    if (host.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)) host = host.mid(8);
    else if (host.startsWith(QLatin1String("http://"), Qt::CaseInsensitive)) host = host.mid(7);
    return host.isEmpty() ? label : label + QStringLiteral(" at ") + host;
  }

  // How much of a provider's own prose an error may quote (server upstream.go parity).
  inline constexpr int MAX_PROVIDER_DETAIL = 200;

  // Provider prose is untrusted: the configured key itself (8+ chars) struck out, control characters out,
  // URLs and token-shaped runs redacted, whitespace collapsed, hard-truncated (browser sanitizeProviderText).
  inline QString sanitizeProviderText(QString text, const QString& secret = QString()) {
    if (secret.size() >= 8) text.replace(secret, QStringLiteral("[redacted]"));
    text.truncate(4 * MAX_PROVIDER_DETAIL);
    for (QChar& c : text)
      if (!c.isPrint()) c = QLatin1Char(' ');
    static const QRegularExpression url(QStringLiteral(R"([a-zA-Z][a-zA-Z0-9+.-]*://\S+)"));
    static const QRegularExpression tokenish(
        QStringLiteral(R"((?:bearer|basic) +[A-Za-z0-9._~+/=-]{8,})"
                       R"(|\b(?:sk|pk|api[-_]?key|key|token|secret)[-_=:][A-Za-z0-9._-]{6,})"
                       R"(|[A-Za-z0-9_-]{24,})"),
        QRegularExpression::CaseInsensitiveOption);
    text.replace(url, QStringLiteral("[redacted]"));
    text.replace(tokenish, QStringLiteral("[redacted]"));
    text = text.simplified();
    if (text.size() > MAX_PROVIDER_DETAIL)
      text = text.left(MAX_PROVIDER_DETAIL - 1).trimmed() + QStringLiteral("…");
    return text;
  }

  // Shared HTTP outcome triage: transport error / non-2xx (surfacing the server's JSON
  // "message"), phrased like the browser's unreachableText. `serverHost` => a 401/403 is OUR session;
  // `secret`, the request's own key, never comes back in the text.
  inline bool httpFailed(const QString& endpoint, int status, const QByteArray& body,
                  const QString& err, std::function<void(LlmReply)>& done,
                  const QString& serverHost = QString(), const QString& secret = QString()) {
    if (status == 0) {
      done(failReply(LlmFailure::TRANSPORT,
                     QStringLiteral("Couldn't reach %1 (%2)")
                         .arg(endpoint,
                              err.isEmpty() ? QStringLiteral("network error") : err)));
      return true;
    }
    if (!serverHost.isEmpty() && net::isAuthStatus(status)) {
      LlmReply r = failReply(LlmFailure::EXPIRED,
                             QStringLiteral("Your session on %1 has expired — reconnect to "
                                            "that server, then send this again.")
                                 .arg(serverHost));
      r.expiredHost = serverHost;   // the chat's "Reconnect to <host>" CTA target
      done(r);
      return true;
    }
    if (!net::isOkStatus(status)) {
      const QJsonObject o = QJsonDocument::fromJson(body).object();
      const QString detail = o.value("message").toString(
          o.value("error").toObject().value("message").toString(
              o.value("error").toString()));
      const QString clean = sanitizeProviderText(detail, secret);
      // The reason is said ONCE (contract §6.3): the endpoint labels the provider's
      // own message, and nothing restates it — no status, no second sentence.
      const QString why = clean.isEmpty() ? QStringLiteral("HTTP %1").arg(status) : clean;
      // The server's 503 llmDisabled is a typed Disabled (browser kind parity) - a configure hint, not a
      // broken transport. Its message IS the sentence, never run through the "<provider> at <host>:" wrapper.
      const bool disabled = o.value("code").toString() == QLatin1String("llmDisabled");
      done(failReply(disabled ? LlmFailure::DISABLED : LlmFailure::HTTP,
                     disabled ? why : QStringLiteral("%1: %2").arg(endpoint, why)));
      return true;
    }
    return false;
  }

  // §6.5: the key rides plain http only to a loopback host (a local mock or proxy the user named).
  // The disabled reason to fail with, or "" when `url` may carry it.
  inline QString plainHttpRefusal(const QString& url) {
    const QUrl u(url);
    if (u.scheme().compare(QLatin1String("http"), Qt::CaseInsensitive) != 0 ||
        net::ServerClient::isLoopbackHost(u.host()))
      return QString();
    return QStringLiteral("refusing to send the API key to '%1' over plain http — use https").arg(u.host());
  }

  // The §6.5 headers: the session key and the Messages API version. No Authorization, and never the
  // direct-browser-access header, which only a web or extension page sends.
  inline QList<QPair<QByteArray, QByteArray>> anthropicHeaders(const QString& key) {
    const QString version = providersCanon().value(QStringLiteral("anthropicUpstream")).toObject()
                                .value(QStringLiteral("version")).toString();
    return {{QByteArrayLiteral("x-api-key"), key.toUtf8()},
            {QByteArrayLiteral("anthropic-version"), version.toUtf8()}};
  }

  // §6.3's stop reasons, never parsed as plans: max_tokens is truncated, refusal a refusal. True when
  // `r` (its text and stopReason filled) was answered as one of them.
  inline bool settledByStopReason(LlmReply& r, std::function<void(LlmReply)>& done) {
    if (r.stopReason == QLatin1String("max_tokens")) {
      r.failure = LlmFailure::TRUNCATED;
      r.error = QStringLiteral("Response truncated — the model hit its output "
                               "limit; try a shorter request");
    } else if (r.stopReason == QLatin1String("refusal")) {
      r.failure = LlmFailure::REFUSAL;
      r.error = r.text.isEmpty() ? QStringLiteral("The model refused this request") : r.text;
    } else {
      return false;
    }
    done(r);
    return true;
  }

  // ollama's done_reason / openai's finish_reason in §6.3's stop vocabulary: length is max_tokens,
  // openai's content_filter a refusal (llm-providers.md §6.1, §6.2); anything else is no stop.
  inline QString wireStopReason(const QString& wire, const QJsonObject& o) {
    const QString why = wire == QLatin1String("openai")
                            ? o.value("choices").toArray().at(0).toObject().value("finish_reason").toString()
                            : o.value("done_reason").toString();
    if (why == QLatin1String("length")) return QStringLiteral("max_tokens");
    if (wire == QLatin1String("openai") && why == QLatin1String("content_filter")) return QStringLiteral("refusal");
    return QString();
  }

  // Shared handler for the ollama / openai-compat chat POSTs: HTTP triage, the §6.6 pictures, the stop
  // reasons, then `pick` extracts the reply text (BadResponse when it isn't one). openai reads a parts
  // array as its text parts, and a null content as a blank reply when a picture was kept.
  inline std::function<void(int, QByteArray, QString)> textReplyHandler(
      QString endpoint, QString wire, std::function<void(LlmReply)> done,
      QJsonValue (*pick)(const QJsonObject&), const char* malformedMsg, QString secret = QString()) {
    return [endpoint = std::move(endpoint), wire = std::move(wire), done = std::move(done), pick,
            malformedMsg, secret = std::move(secret)](int status, QByteArray resp, QString err) mutable {
      if (httpFailed(endpoint, status, resp, err, done, QString(), secret)) return;
      const QJsonObject o = QJsonDocument::fromJson(resp).object();
      LlmReply r;
      keepReplyImages(replyImageParts(wire, o), r);
      const QJsonValue content = pick(o);
      const bool widened = wire == QLatin1String("openai");
      std::optional<QString> text = widened ? openaiText(content)
                                            : content.isString() ? std::optional<QString>(content.toString())
                                                                 : std::nullopt;
      if (!text && widened && !r.images.isEmpty() && (content.isNull() || content.isUndefined())) text = QString();
      r.text = text.value_or(QString());
      r.stopReason = wireStopReason(wire, o);
      if (settledByStopReason(r, done)) return;
      if (!text) {
        done(failReply(LlmFailure::BAD_RESPONSE, QString::fromUtf8(malformedMsg)));
        return;
      }
      r.ok = true;
      r.text = *text;
      done(r);
    };
  }

  // Shared GET-probe triage: transport / non-2xx failures fill `detail`; a
  // 2xx body is handed to `fill` to interpret.
  inline std::function<void(int, QByteArray, QString)> probeHandler(
      std::function<void(LlmProbeResult)> done,
      std::function<void(const QJsonObject&, LlmProbeResult&)> fill) {
    return [done = std::move(done), fill = std::move(fill)](int status, QByteArray body,
                                                            QString err) mutable {
      LlmProbeResult r;
      if (status == 0) {
        r.detail = err.isEmpty() ? QStringLiteral("network error") : err;
      } else if (!net::isOkStatus(status)) {
        r.detail = QStringLiteral("HTTP %1").arg(status);
      } else {
        fill(QJsonDocument::fromJson(body).object(), r);
      }
      done(r);
    };
  }


}  // namespace stencil::llm
