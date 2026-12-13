#include "ConsoleHostParts.hpp"
#include "CanvasWidget.hpp"
#include "ChatPlanTarget.hpp"
#include "ChatSessionController.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "displayName.hpp"
#include "PairTarget.hpp"
#include "fetchGuard.hpp"
#include "fileBytes.hpp"
#include "../../support/localPath.hpp"

#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

// The session flows: pictures and projects in, the servers and the browser hand-off. Browser twin: the facade calls in js/console/shell/handlersSession.js.

namespace stencil::gui {

  using support::ConsoleOutput;

  namespace {
    bool isWebUrl(const QString& ref) {
      return ref.startsWith(QLatin1String("http://"), Qt::CaseInsensitive) || ref.startsWith(QLatin1String("https://"), Qt::CaseInsensitive);
    }
    QString when(qint64 ms) { return ms > 0 ? QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QString(); }
    QString orDefault(const QString& v, const char* fallback) { return v.isEmpty() ? QString::fromLatin1(fallback) : v; }
    // Every column but the last padded to its widest cell, two spaces between.
    QStringList padColumns(const QVector<QStringList>& rows) {
      QVector<int> widths;
      for (const QStringList& r : rows)
        for (int i = 0; i < r.size(); ++i) {
          if (widths.size() <= i) widths.push_back(0);
          widths[i] = qMax(widths[i], int(r[i].size()));
        }
      QStringList out;
      for (const QStringList& r : rows) {
        QString line;
        for (int i = 0; i < r.size(); ++i) line += (i + 1 == r.size() ? r[i] : r[i].leftJustified(widths[i])) + (i + 1 == r.size() ? QString() : QStringLiteral("  "));
        out << line;
      }
      return out.isEmpty() ? QStringList{QStringLiteral("(no projects)")} : out;
    }
    const stencil::net::ServerProject* matchServerProject(const QVector<stencil::net::ServerProject>& all, const QString& ref, const QString& url) {
      for (const auto& p : all)
        if ((p.id == ref || p.name.compare(ref, Qt::CaseInsensitive) == 0) && (url.isEmpty() || p.serverUrl == url)) return &p;
      return nullptr;
    }
  }  // namespace

  QString ConsoleHost::localProjectId(const QString& ref) const {
    for (const Project& p : hooks.projects->projectList)
      if (QString::fromStdString(p.meta.id) == ref || QString::compare(QString::fromStdString(p.meta.name), ref, Qt::CaseInsensitive) == 0)
        return QString::fromStdString(p.meta.id);
    return {};
  }

  void ConsoleHost::upload(const QString& ref, support::ConsoleDone done) {
    if (ref.isEmpty()) {
      hooks.openImageDialog(false);
      return done(ConsoleOutput::plain(QStringLiteral("pick a file in the Open Image window")));
    }
    const auto landed = [done, ref](bool ok, const QString& err) {
      done(ok ? ConsoleOutput::plain(QStringLiteral("loaded ") + ref) : ConsoleOutput::error(err));
    };
    if (isWebUrl(ref)) return hooks.planTarget()->openUrlThen(ref, hooks.projects->incognito, landed);
    if (!QFileInfo::exists(support::expandHomePath(ref)))
      return done(ConsoleOutput::error(QStringLiteral("no file at %1 — give a path or an http(s) URL").arg(ref)));
    hooks.planTarget()->openFileThen(ref, landed);
  }

  void ConsoleHost::applyLayoutFrom(const QString& ref, support::ConsoleDone done) {
    if (isWebUrl(ref)) {
      return net::fetchGuard::get(hooks.window, QUrl(ref), /*strict=*/false, [this, ref, done](const QByteArray& body, const QString& err) {
        if (!err.isEmpty()) return done(ConsoleOutput::error(QStringLiteral("could not fetch %1: %2").arg(ref, err)));
        applyLayoutJson(QString::fromUtf8(body), done);
      });
    }
    const QString path = support::expandHomePath(ref);
    QByteArray bytes;
    if (!QFileInfo(path).isFile() || QFileInfo(path).size() > net::fetchGuard::maxFetchBytes() || !readFileBytes(path, bytes))
      return done(ConsoleOutput::error(QStringLiteral("no layout file at %1 — give a path or an http(s) URL").arg(ref)));
    applyLayoutJson(QString::fromUtf8(bytes), std::move(done));
  }

  void ConsoleHost::open(const QString& ref, support::ConsoleDone done) {
    if (openLaunchLink(ref, done)) return;   // ConsoleHostLaunch.cpp
    if (isWebUrl(ref) || QFileInfo::exists(support::expandHomePath(ref))) return upload(ref, std::move(done));
    const QString id = localProjectId(ref);
    if (!id.isEmpty()) {
      const QString name = support::shortName(QString::fromStdString(hooks.projects->findProject(id.toStdString())->meta.name));
      const bool known = hooks.projects->loadProjectIntoCanvas(id, true, [done, name](bool ok) {
        done(ok ? ConsoleOutput::plain(QStringLiteral("opened ") + name) : ConsoleOutput::error(QStringLiteral("could not open ") + name));
      });
      if (!known) done(ConsoleOutput::error(QStringLiteral("could not open ") + name));
      return;
    }
    if (!hooks.remote->conns())
      return done(ConsoleOutput::error(QStringLiteral("no project called '%1' — '/projects' lists them").arg(ref)));
    hooks.remote->conns()->sharedProjectsAsync([this, ref, done](QVector<stencil::net::ServerProject> all) {
      const auto* p = matchServerProject(all, ref, QString());
      if (!p) return done(ConsoleOutput::error(QStringLiteral("no project called '%1' — '/projects' lists them").arg(ref)));
      hooks.projects->flows.openServerProject(p->serverUrl, p->id);
      done(ConsoleOutput::plain(QStringLiteral("opening %1 from %2").arg(p->name, pairTarget::spokenPlace(p->serverUrl))));
    });
  }

  QString ConsoleHost::openInNewWindow(const QString& ref) {
    const QString id = localProjectId(ref);
    if (id.isEmpty()) return QStringLiteral("no saved project called '%1' — 'ls' lists them").arg(ref);
    hooks.projects->flows.openProjectInNewWindow(id);
    return {};
  }

  // `*` marks the open project; the long form (`ll`) adds the size, colour and date columns.
  QStringList ConsoleHost::localProjectsRows(bool longForm) const { return padColumns(localProjectCells(longForm)); }

  QVector<QStringList> ConsoleHost::localProjectCells(bool longForm) const {
    QVector<QStringList> rows;
    for (const Project& p : hooks.projects->projectList) {
      const QString id = QString::fromStdString(p.meta.id);
      QStringList row{(id == hooks.projects->activeProjectId ? QStringLiteral("* ") : QStringLiteral("  ")) + orDefault(QString::fromStdString(p.meta.name), "Untitled"),
                      QStringLiteral("local")};
      if (longForm)
        row << (p.meta.imageW > 0 ? QStringLiteral("%1x%2").arg(p.meta.imageW).arg(p.meta.imageH) : QString())
            << QString::fromStdString(p.meta.color) << when(p.meta.updatedAt);
      rows.push_back(row);
    }
    return rows;
  }

  void ConsoleHost::projectsThen(const QString& serverUrl, bool longForm, std::function<void(QStringList)> done) {
    QVector<QStringList> rows = serverUrl.isEmpty() ? localProjectCells(longForm) : QVector<QStringList>{};
    if (!hooks.remote->conns()) return done(padColumns(rows));
    // A pairing's address is never printed (contracts/pair §7): its rows name the host.
    hooks.remote->conns()->sharedProjectsAsync([this, serverUrl, longForm, rows, done](QVector<stencil::net::ServerProject> all) mutable {
      for (const auto& p : all) {
        if (!serverUrl.isEmpty() && p.serverUrl != serverUrl) continue;
        const QString where = net::ServerClient::isPairAddress(p.serverUrl) ? pairTarget::hostBadgeLabel(hooks.pairing(), p.serverUrl)
                                                                            : QStringLiteral("server ") + p.serverUrl;
        QStringList row{QStringLiteral("  ") + orDefault(p.name, "Untitled"), where};
        if (longForm) row << (p.imageW > 0 ? QStringLiteral("%1x%2").arg(p.imageW).arg(p.imageH) : QString()) << p.color << when(p.updatedAt);
        rows.push_back(row);
      }
      done(padColumns(rows));
    });
  }

  QStringList ConsoleHost::connectionsRows() const {
    QStringList out;
    for (const QString& url : pairTarget::serverUrls(hooks.remote->conns() ? hooks.remote->conns()->urls() : QStringList()))   // §7
      out << QStringLiteral("  ") + url;
    return out.isEmpty() ? QStringList{QStringLiteral("(no server connections)")} : out;
  }

  void ConsoleHost::connectThen(const QString& url, const QString& token, std::function<void(QString err)> done) {
    using Kind = stencil::net::ServerClient::CredentialKind;
    hooks.ensureConnections()->connectToAsync(url, token, [this, done](bool ok, QString err) {
      if (ok) hooks.warnInsecureConnections();
      done(ok ? QString() : err);
    }, token.isEmpty() ? Kind::NONE : Kind::SESSION);
  }

  QString ConsoleHost::disconnect(const QString& url) {
    using stencil::net::ServerClient;
    // The newest SERVER: a pairing's connection ends with the pairing, never from here (§7).
    const QStringList servers = pairTarget::serverUrls(hooks.remote->conns() ? hooks.remote->conns()->urls() : QStringList());
    const QString last = servers.isEmpty() ? QString() : servers.last();
    if (ServerClient::isPairAddress(ServerClient::normalizeBase(url))) return QStringLiteral("that is a pairing — leave it from the Pairing window");
    if (last.isEmpty()) return QStringLiteral("no server connections");
    if (!url.isEmpty() && !hooks.remote->conns()->find(url)) return QStringLiteral("not connected to %1").arg(url);
    hooks.remote->conns()->disconnectFrom(url.isEmpty() ? last : url);
    return {};
  }

  void ConsoleHost::fetchThen(const QString& name, const QString& serverUrl, support::ConsoleDone done) {
    if (!hooks.remote->conns()) return done(ConsoleOutput::error(QStringLiteral("no server connections — '/connect <url>' first")));
    hooks.remote->conns()->sharedProjectsAsync([this, name, serverUrl, done](QVector<stencil::net::ServerProject> all) {
      const auto* p = matchServerProject(all, name, serverUrl);
      if (!p) return done(ConsoleOutput::error(QStringLiteral("no server project called '%1'").arg(name)));
      hooks.projects->flows.openServerProject(p->serverUrl, p->id);
      done(ConsoleOutput::plain(QStringLiteral("fetched %1 from %2").arg(p->name, pairTarget::spokenPlace(p->serverUrl))));
    });
  }

  void ConsoleHost::browser(bool incognito, support::ConsoleDone done) {
    QString err;
    const QString url = hooks.projects->flows.browserLaunchUrl(incognito, &err);
    if (url.isEmpty()) return done(ConsoleOutput::error(err));
    QDesktopServices::openUrl(QUrl(url));
    done(ConsoleOutput::plain(QStringLiteral("opened in the browser")));
  }

}  // namespace stencil::gui
