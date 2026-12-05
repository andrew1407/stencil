// The shared chat's two routes (contracts/pair/pair-contract.md §6, §6c): a guest's message with its pictures,
// and one picture of the host's transcript. Browser twin: browser/js/net/pair/host/responder.js.
#include "PairResponder.hpp"

namespace stencil::net::pair {

  namespace {
    constexpr auto err = errorResponse;
  }  // namespace

  PairResponse chatRoute(const PairRequest& req, const PairChatHook* chat, const Caps& caps) {
    if (!chat || !chat->shared || !chat->shared())
      return err(409, QStringLiteral("chatOff"), QStringLiteral("the host is not sharing its chat"));
    // Busy is asked before the body is decoded: a full queue never pays for a 64 MiB base64 parse.
    const bool busy = (chat->waiting && chat->waiting() >= caps.maxChatPending) ||
                      (chat->waitingMine && chat->waitingMine() >= caps.maxChatPendingPerGuest);
    if (busy)
      return err(429, QStringLiteral("rateLimited"), QStringLiteral("the host is still answering earlier messages"));
    QString text;
    QList<PairChatImage> images;
    if (const QString bad = chatPostOf(req.body, caps, text, images); !bad.isEmpty())
      return err(400, QStringLiteral("badRequest"), bad);
    if (chat->post) chat->post(text, images);
    return {202, {{"content-type", "application/json"}}, QByteArrayLiteral("{}")};
  }

  PairResponse chatImageRoute(const QString& id, const PairChatHook* chat) {
    const bool on = chat && chat->shared && chat->shared() && chat->image && isChatImageId(id);
    const std::optional<PairChatImage> img = on ? chat->image(id) : std::optional<PairChatImage>();
    if (!img) return err(404, QStringLiteral("notFound"), QStringLiteral("not found"));
    return {200, {{"content-type", img->type}, {"x-content-type-options", "nosniff"}}, img->bytes};
  }

}  // namespace stencil::net::pair
