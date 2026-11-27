#pragma once
// The host's answer to a guest's tunnelled request: the server's route subset over the shared set
// (contracts/pair/pair-contract.md §6), shaped as server/internal/protocol answers it.
// Browser twin: browser/js/net/pair/host/responder.js; corpus common/fixtures/pair/routes.json.
#include "PairChat.hpp"
#include "PairHostStore.hpp"

#include <QByteArray>
#include <functional>
#include <optional>
#include <QJsonObject>
#include <QStringList>
#include <QString>

namespace stencil::net::pair {

  // A request head's fields, `headers` lower-case names to strings.
  struct PairRequest {
    QString method;
    QString path;
    QString query;
    QJsonObject headers;
    QByteArray body;
  };

  struct PairResponse {
    int status = 0;
    QJsonObject headers;
    QByteArray body;
  };

  // `token.prefix` and `token.randomBytes` random bytes as lowercase hex.
  QString randomPairToken();
  // The type the server derives from a file's ext (mediaTypes.json `surfaces.server.image`).
  QString contentTypeForExt(const QString& ext);

  // What a `view` guest may ask (§6b): a read, its token, a message to the shared chat, the path's segments
  // decoded as the route reads them. The host keeps no body of anything else it sends (§4).
  bool viewerMay(const QString& method, const QString& path);
  // The host's shared chat (§6c): whether it shares, one more message with its pictures, how many guests'
  // messages wait (429 at caps.maxChatPending) and how many of this guest's (caps.maxChatPendingPerGuest),
  // and a picture of its transcript by id (none: 404).
  struct PairChatHook {
    std::function<bool()> shared;
    std::function<void(const QString& text, const QList<PairChatImage>& images)> post;
    std::function<int()> waiting = {};
    std::function<int()> waitingMine = {};
    std::function<std::optional<PairChatImage>(const QString& id)> image = {};
  };

  // The server's error body, `{code, message}` as JSON.
  PairResponse errorResponse(int status, const QString& code, const QString& message);

  // §6c's routes: `POST /pair/chat` — 409 while not shared, 400 for a body chatPostOf refuses, 429 while its waiting
  // caps are full — and `GET /pair/chat/images/{id}`, 404 for any picture not held.
  PairResponse chatRoute(const PairRequest& req, const PairChatHook* chat, const Caps& caps);
  PairResponse chatImageRoute(const QString& id, const PairChatHook* chat);

  // Hears a guest delete a file the host held (`projectId`, its `kind`): no event tells it (§6).
  using PairRemoved = std::function<void(const QString& projectId, const QString& kind)>;
  // §6's `/projects/{id}/files/{kind}`: read, a guest's first picture or any other kind given, a filestore kind removed.
  PairResponse fileRoute(PairHostStore& store, const QString& id, const QString& kind, const PairRequest& req, bool guest,
                         const PairRemoved& removed = {});

  // `tokens`: the newest `token.maxPerLink` this link minted. A `guest` write (any but the host's own) is charged to
  // the guests' caps; a `viewer` (§6b) reads, anything else 403 before its route but `POST /pair/chat` (no `chat`: 409).
  PairResponse respond(PairHostStore& store, QStringList& tokens, const PairRequest& req, bool guest = true,
                       bool viewer = false, const PairChatHook* chat = nullptr, const PairRemoved& removed = {});

}  // namespace stencil::net::pair
