#pragma once
// REST mirror of server/internal/protocol; live edits ride a raw QTcpSocket NDJSON transport (no WebSocket dependency).
#include "connectionStore.hpp"
#include "blockedRanges.hpp"
#include "httpStatus.hpp"
#include "RequestTransport.hpp"
#include <QHostAddress>
#include <QList>
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>
#include <memory>

namespace stencil::net {

  struct ServerProject {
    QString id;
    QString name;
    // Mirrors protocol.ProjectRecord.Color; empty = theme default.
    QString color;
    QString description;
    QStringList keywords;
    // protocol.ProjectRecord.BlankColor; non-empty marks a recolourable blank project.
    QString blankColor;
    bool hasImage = false;
    int imageW = 0;
    int imageH = 0;
    QString source;
    QString resource;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
    // Epoch ms; 0 = never (protocol.ProjectRecord.ExpiresAt).
    qint64 expiresAt = 0;
    // Monotonic edit version (LWW guard); echoed back on PUT to detect a 409.
    qint64 version = 0;
    // protocol.ProjectRecord.OriginalHash: hex SHA-256 of the stored original; empty on an older
    // server or a project without one.
    QString originalHash;
    // Stamped by ConnectionManager::sharedProjects() so open/save route back to the right connection.
    QString serverUrl;
  };

  // The REST surface is asynchronous throughout and completions run on the GUI thread; a caller
  // that must await one (an op plan's connect) resumes from the completion itself.
  class ServerClient {
   public:
    // Expired (401/403) is deliberately not Error: the server is fine and the saved row is kept for re-sign-in.
    enum class Status { CONNECTING, CONNECTED, EXPIRED, ERROR };
    enum class GuardOutcome { COMMITTED, CONFLICT, FAILED };
    // Browser parity: ServerConnection.credentialKind. Admin has proven it can mint a session token.
    enum class CredentialKind { NONE, SESSION, ADMIN };

    explicit ServerClient(const QString& url);
    // A client whose requests leave through `transport` (a pairing's tunnel) instead of QNAM.
    ServerClient(const QString& url, std::unique_ptr<RequestTransport> transport);
    ~ServerClient();

    bool needsReauth() const { return status == Status::EXPIRED; }

    static QString normalizeBase(const QString& raw);
    // Split "<url>#token=<tok>" BEFORE normalizeBase, which drops the fragment.
    static QString splitInviteToken(const QString& raw, QString& token);
    static QString inviteLink(const QString& base, const QString& token);
    // Loopback (127/8, ::1, *.localhost) keeps plaintext http — the bytes never hit the network; a bare remote host gets https.
    static bool isLoopbackHost(const QString& host);
    // http to a non-loopback host sends the bearer token in cleartext — the UI warns.
    static bool isInsecureRemote(const QString& base);
    // blockedRanges `serverTarget` with allowPrivate on a literal host: a user may name a LAN or local
    // server, never a link-local, metadata, unspecified, multicast or reserved address.
    static bool isRefusedTarget(const QString& base);
    // `https://<linkId>.pair.invalid` (net/pair/PairConfig.hpp): refused, never saved, never invited to.
    static bool isPairAddress(const QString& base);
    // A server named by a name is judged by every address the name resolved to, as the CLI and the bot judge it.
    static bool refusesResolved(const QList<QHostAddress>& addresses) {
      for (const QHostAddress& a : addresses)
        if (blockedRanges::blocked(a, blockedRanges::Policy::SERVER_TARGET, {false, true})) return true;
      return false;
    }

    const QString& getBase() const { return base; }
    TransportFeed* transportFeed() const { return transport->feed(); }
    const QString& getToken() const { return token; }
    // Outlives server restarts (a minted session token does not), so snapshot() persists it.
    const QString& getCredential() const { return credential; }
    const QString& lastError() const { return err; }
    Status getStatus() const { return status; }
    CredentialKind credentialKind() const { return kind; }
    bool isAdmin() const { return kind == CredentialKind::ADMIN; }

    static QString kindTag(CredentialKind k);
    static CredentialKind kindFromTag(const QString& tag);

    // Completions run on the GUI thread; callers guard captures with QPointer. After the client
    // dies the reply is a no-op — the connection is bound to its transport.
    void connectAsync(const QString& token, std::function<void(bool ok)> done,
                      CredentialKind hint = CredentialKind::NONE);
    void reconnectAsync(std::function<void(bool ok)> done);
    // Pages are walked to the end; a server still handing out cursors after constants.json NETWORK.listPagesMax is cut off.
    static int maxListPages();
    void listProjectsAsync(std::function<void(bool ok, QVector<ServerProject> projects)> done);
    // `extra`: optional CreateProjectRequest fields (blankColor, expiresAt epoch ms, …) sent as given.
    void createProjectAsync(const QString& name, const QString& source, const QString& resource,
                            bool hasImage, int w, int h,
                            std::function<void(bool ok, QString id, qint64 version)> done,
                            const QJsonObject& extra = QJsonObject());
    // `knownVersion` >= 0 revalidates: unchanged answers ok with only meta.version set and no layout.
    void getProjectAsync(const QString& id,
                         std::function<void(bool ok, ServerProject meta, QJsonObject layout)> done,
                         qint64 knownVersion = -1);
    void updateProjectAsync(const QString& id, const QString& name, const QJsonObject& layout,
                            qint64 version,
                            std::function<void(bool ok, qint64 newVersion, bool conflict)> done);
    void updateProjectColorAsync(const QString& id, const QString& color, qint64 version,
                                 std::function<void(bool ok, qint64 newVersion, bool conflict)> done);
    void updateProjectFieldsAsync(const QString& id, const QJsonObject& fields, qint64 version,
                                  std::function<void(bool ok, qint64 newVersion, bool conflict)> done) {
      putGuarded(id, fields, version, std::move(done));
    }
    void updateProjectDescriptionAsync(const QString& id, const QString& description, qint64 version,
                                       std::function<void(bool ok, qint64 newVersion, bool conflict)> done) {
      updateProjectFieldsAsync(id, QJsonObject{{"description", description}}, version, std::move(done));
    }
    void updateProjectKeywordsAsync(const QString& id, const QStringList& keywords, qint64 version,
                                    std::function<void(bool ok, qint64 newVersion, bool conflict)> done) {
      updateProjectFieldsAsync(id, QJsonObject{{"keywords", QJsonArray::fromStringList(keywords)}}, version, std::move(done));
    }
    void updateProjectNameAsync(const QString& id, const QString& name, qint64 version,
                                std::function<void(bool ok, qint64 newVersion, bool conflict)> done);
    void uploadFileAsync(const QString& id, const QString& kind, const QByteArray& bytes,
                         const QString& ext, int w, int h, std::function<void(bool ok)> done);
    void downloadFileAsync(const QString& id, const QString& kind,
                           std::function<void(bool ok, QByteArray data)> done);
    // Filestore-only kinds (video/variantN/chat) — the idempotent DELETE route (llm-contract.md §9).
    void deleteFileAsync(const QString& id, const QString& kind,
                         std::function<void(bool ok)> done);
    void deleteProjectAsync(const QString& id, std::function<void(bool ok)> done);
    // A fresh session minted with the credential; the live token is untouched.
    void mintInviteAsync(std::function<void(bool ok, QString link)> done);

    // Guarded-write loop: `attempt` does one PUT; on a non-final Conflict `resolve` re-reads and merges.
    static void runGuardedWriteAsync(
        int attempts, qint64 startVersion,
        std::function<void(qint64 version, std::function<void(GuardOutcome)> cb)> attempt,
        std::function<void(qint64 version, std::function<void(bool ok, qint64 newVersion)> cb)> resolve,
        std::function<void(GuardOutcome)> done);

   private:
    // `bearer` overrides the session token (invite mint); empty = token.
    TransportRequest buildRequest(const QByteArray& method, const QString& path, const QByteArray& body,
                                  const QString& contentType, const QString& bearer = QString()) const;
    // `retried` marks the one credential re-mint retry, so a refusal never mints twice.
    // `ifNoneMatch`: an ETag to revalidate against (a 304 answers unchanged); a re-minted retry drops it.
    void requestAsync(const QByteArray& method, const QString& path, const QByteArray& body,
                      const QString& contentType,
                      std::function<void(int status, QByteArray body)> done,
                      bool retried = false, const QByteArray& ifNoneMatch = QByteArray());
    bool failConnect(int http, bool warn);   // refused (401/403): EXPIRED, else ERROR; the token dropped; false
    bool adoptMinted(const QByteArray& body, CredentialKind k);   // a /auth/token answer: CONNECTED as `k`, or ERROR
    // A 409 arrives as the third `done` arg (conflict).
    void putGuarded(const QString& id, QJsonObject obj, qint64 version,
                    std::function<void(bool, qint64, bool)> done);

    std::unique_ptr<RequestTransport> transport;
    QString base, token, credential;
    CredentialKind kind = CredentialKind::NONE;
    QString err;
    Status status = Status::CONNECTING;
  };

  class ConnectionManager : public QObject {
    Q_OBJECT
   public:
    explicit ConnectionManager(QObject* parent = nullptr);
    ~ConnectionManager() override;

    // `kindHint` is a previously proven CredentialKind from the saved set.
    void connectToAsync(const QString& url, const QString& token,
                        std::function<void(bool ok, QString err)> done,
                        ServerClient::CredentialKind kindHint = ServerClient::CredentialKind::NONE);
    // A launch link's token for a saved server: it connects for this session while snapshot()
    // keeps `saved`, so a link never replaces a saved credential (launch-uri.md §2).
    void connectSessionOnlyAsync(const QString& url, const QString& token, const SavedServer& saved,
                                 std::function<void(bool ok, QString err)> done);
    void disconnectFrom(const QString& url = QString());
    // A client connected over its own transport; false (and it is deleted) when its base is live.
    bool adopt(ServerClient* client);
    // QList::move semantics; emits changed() so the order persists. Browser: ConnectionManager.reorder().
    void reorder(int from, int to);
    // Callers guard `done`'s captures for their own lifetime.
    void reconnectAsync(const QString& url, std::function<void(bool ok, QString err)> done);
    // connectToAsync() cannot re-sign an expired row: a refused client keeps its place and trips
    // the "already connected" guard. Falls back to connectToAsync for an unlisted url.
    void reauthenticateAsync(const QString& url, const QString& token,
                             std::function<void(bool ok, QString err)> done);
    void reconnectAllAsync();

    QStringList urls() const;
    ServerClient* find(const QString& url) const;
    const QVector<ServerClient*>& getClients() const { return clients; }

    QVector<SavedServer> snapshot() const;
    // Bases the user disconnected here, dropped from the saved set; a reconnect takes one back.
    const QStringList& getForgotten() const { return forgotten; }

    // Fans out listProjectsAsync to every client; callers guard `done`'s captures.
    void sharedProjectsAsync(std::function<void(QVector<ServerProject> projects)> done) const;

   signals:
    void changed();

   private:
    // The handshake once the target is judged.
    void dial(const QString& base, const QString& cred, std::function<void(bool ok, QString err)> done,
              ServerClient::CredentialKind kindHint);

    QVector<ServerClient*> clients;
    QStringList forgotten;
    // base → the saved credential snapshot() writes in place of a session-only one.
    QHash<QString, SavedServer> sessionOnly;
    // Held so this manager's destruction takes their transport with them, severing the in-flight callback.
    QVector<ServerClient*> pending;
  };

}  // namespace stencil::net
