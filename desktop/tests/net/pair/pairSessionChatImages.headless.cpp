// The shared chat's pictures (contracts/pair/pair-contract.md §6c) in the pairing session suite: an entry's
// `images` read as a guest validates them; the host's store — its ids, the cap evicting the oldest, pictures leaving
// with their entries and all of them when sharing stops; the image route's answer; and a guest posting pictures and
// reading the host's back over the link. Browser twin: browser/tests/net/pair/sharedChat.test.js.
#include "pairSessionParts.hpp"

#include "PairResponder.hpp"

#include <QBuffer>
#include <QImage>

using namespace stencil::net::pair;

namespace pairsession {

  namespace {
    QByteArray png(int w, QRgb fill) {
      QImage img(w, 3, QImage::Format_ARGB32);
      img.fill(fill);
      QByteArray bytes;
      QBuffer buf(&bytes);
      buf.open(QIODevice::WriteOnly);
      img.save(&buf, "PNG");
      return bytes;
    }

    bool dropped(const QJsonObject& e) {
      std::optional<bool> on, ready;
      PairChatEntry entry;
      return !chatEventOf(e, on, ready, entry);
    }

    void entriesNameTheirPictures() {
      QJsonObject e{{"type", "chatEntry"}, {"id", 4}, {"role", "user"}, {"text", "look"}, {"by", "G"}, {"pending", false}};
      std::optional<bool> on, ready;
      PairChatEntry entry;
      check(chatEventOf(e, on, ready, entry) && entry.images.isEmpty(), "an entry without images shows none");
      e.insert("images", QJsonArray{QJsonObject{{"id", "abcd1234"}, {"type", "image/png"}},
                                    QJsonObject{{"id", "zz99zz99zz"}, {"type", "image/webp"}}});
      check(chatEventOf(e, on, ready, entry) && entry.images.size() == 2 && entry.images[1].id == QLatin1String("zz99zz99zz") &&
                entry.images[1].type == QLatin1String("image/webp"), "an entry's pictures, oldest first");
      const auto with = [&e](const QJsonValue& images) { QJsonObject o = e; o.insert("images", images); return o; };
      check(dropped(with(QJsonValue())) && dropped(with("abcd1234")) && dropped(with(QJsonObject())),
            "images that are not an array drop the entry");
      check(dropped(with(QJsonArray{QJsonObject{{"id", "ABCD1234"}, {"type", "image/png"}}})) &&
                dropped(with(QJsonArray{QJsonObject{{"id", "abc"}, {"type", "image/png"}}})) &&
                dropped(with(QJsonArray{QJsonObject{{"id", "abcd1234"}, {"type", "image/gif"}}})) &&
                dropped(with(QJsonArray{QJsonObject{{"id", "abcd1234"}}})) && dropped(with(QJsonArray{"abcd1234"})),
            "an id off chat.imageIdPattern, a type off chat.imageTypes or a missing field drops the entry");
      QJsonArray many;
      for (int i = 0; i <= config().caps.maxChatImages; ++i) many.append(QJsonObject{{"id", "abcd1234"}, {"type", "image/png"}});
      check(dropped(with(many)), "more than caps.maxChatImages drops the entry");
      PairChatEntry out{1, QStringLiteral("assistant"), QStringLiteral("made"), QString(), false, {}};
      check(!chatEntryMessage(out).contains("images"), "an entry with no pictures sends no images");
      for (int i = 0; i <= config().caps.maxChatImages; ++i) out.images.append({QStringLiteral("abcd1234"), QStringLiteral("image/png")});
      check(chatEntryMessage(out).value("images").toArray().size() == config().caps.maxChatImages, "and at most caps.maxChatImages");
    }

    void theHostHoldsTheTranscriptsPictures() {
      PairHostStore store({});
      Caps caps = config().caps;
      const QByteArray one = png(4, 0xffff0000);
      caps.maxChatImageStore = 3 * one.size();
      store.setCaps(caps);
      PairHost host(&store, QStringLiteral("Host"), nullptr);
      const QString a = host.addChatImage({QStringLiteral("image/png"), one});
      const QString b = host.addChatImage({QStringLiteral("image/png"), one});
      check(isChatImageId(a) && isChatImageId(b) && a != b, "each picture its own id, matching chat.imageIdPattern");
      check(!host.chatImage(a), "nothing is served while the host does not share");
      const auto entry = [](qint64 id, const QStringList& ids) {
        PairChatEntry e{id, QStringLiteral("user"), QStringLiteral("e%1").arg(id), QStringLiteral("Host"), false, {}};
        for (const QString& i : ids) e.images.append({i, QStringLiteral("image/png")});
        return e;
      };
      host.shareChat(QList<PairChatEntry>{entry(1, {a}), entry(2, {b})});
      check(host.chatImage(a) && host.chatImage(a)->bytes == one && host.chatImage(a)->type == QLatin1String("image/png"),
            "a shared entry's picture is served by its id");
      const QString c = host.addChatImage({QStringLiteral("image/png"), one});
      const QString d = host.addChatImage({QStringLiteral("image/png"), one});
      host.chatEntry(entry(3, {c, d}));
      check(!host.chatImage(a) && host.chatImage(b) && host.chatImage(d) && host.chatImageCount() == 3,
            "past caps.maxChatImageStore the oldest goes, its entry keeping the id");
      host.chatEntry(entry(2, {}));
      check(!host.chatImage(b) && host.chatImageCount() == 2, "an entry replaced without its picture lets it go");
      for (qint64 i = 4; i < 4 + config().caps.maxChatEntries; ++i) host.chatEntry(entry(i, {}));
      check(host.chatImageCount() == 0, "an entry trimmed off the transcript takes its pictures with it");
      const QString e = host.addChatImage({QStringLiteral("image/png"), one});
      host.chatEntry(entry(900, {e}));
      check(host.chatImage(e).has_value(), "a later picture is held");
      host.shareChat(std::nullopt);
      check(host.chatImageCount() == 0 && !host.chatImage(e), "every picture goes when sharing stops");
      host.shareChat(QList<PairChatEntry>{});
      host.chatEntry(entry(1, {host.addChatImage({QStringLiteral("image/png"), one})}));
      host.close();
      check(host.chatImageCount() == 0, "and when the host closes");
    }

    void theRouteServesWhatIsHeld() {
      PairHostStore store({});
      QStringList tokens{QStringLiteral("t")};
      const QByteArray bytes = png(2, 0xff00ff00);
      int asked = 0;
      const PairChatHook hook{[] { return true; }, {}, {}, {}, [&](const QString& id) {
                                ++asked;
                                return id == QLatin1String("abcd1234") ? std::optional<PairChatImage>(PairChatImage{"image/png", bytes})
                                                                       : std::optional<PairChatImage>();
                              }};
      const auto get = [&](const QString& path, bool viewer) {
        return respond(store, tokens, {"GET", path, "", {{"authorization", "Bearer t"}}, {}}, true, viewer, &hook);
      };
      const PairResponse ok = get(QStringLiteral("/pair/chat/images/abcd1234"), true);
      check(ok.status == 200 && ok.body == bytes && ok.headers.value("content-type") == QLatin1String("image/png") &&
                ok.headers.value("x-content-type-options") == QLatin1String("nosniff"),
            "a held picture is its bytes, typed and nosniff, a viewer's read too");
      asked = 0;
      check(get(QStringLiteral("/pair/chat/images/NOT-AN-ID"), false).status == 404 && asked == 0,
            "an id off the pattern is 404 before the host is asked");
      check(get(QStringLiteral("/pair/chat/images/ffff0000"), false).status == 404, "one not held is 404");
    }
  }  // namespace

  void chatPicturesCross(Pairing& p) {
    entriesNameTheirPictures();
    theHostHoldsTheTranscriptsPictures();
    theRouteServesWhatIsHeld();
    QList<QMetaObject::Connection> links;   // each lambda holds this section's locals: gone with it

    QList<QList<PairChatImage>> posted;
    int asker = 0;
    links << QObject::connect(p.hostSession, &PairSession::chatPosted, &p.owner,
                     [&posted, &asker](const PairHost::GuestView& g, const QString&, const QList<PairChatImage>& images) {
                       posted << images;
                       asker = g.id;
                     });
    QList<PairChatEntry> heard;
    links << QObject::connect(p.guestSession, &PairSession::chatEntryArrived, &p.owner, [&heard](const PairChatEntry& e) { heard << e; });
    const QByteArray mine = png(5, 0xff0000ff), hosts = png(6, 0xffffff00);
    const QString id = p.hostSession->addChatImage({QStringLiteral("image/png"), hosts});
    p.hostSession->shareChat(QList<PairChatEntry>{{1, QStringLiteral("assistant"), QStringLiteral("made"), QString(), false,
                                                   {{id, QStringLiteral("image/png")}}}});
    check(pumpUntil([&heard] { return heard.size() == 1; }) && heard[0].images.size() == 1 && heard[0].images[0].id == id,
          "the guest hears the entry's picture by id");
    int status = -1;
    QByteArray got;
    p.guestSession->fetchChatImage(id, [&](int s, QByteArray b) { status = s; got = b; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 200 && got == hosts, "and reads its bytes from the host");

    status = -1;
    p.guestSession->postChat(QString(), [&status](int s) { status = s; }, {{QStringLiteral("image/png"), mine}});
    check(pumpUntil([&status] { return status >= 0; }) && status == 202, "a picture with no words is taken");
    check(pumpUntil([&posted] { return posted.size() == 1; }) && posted[0].size() == 1 && posted[0][0].bytes == mine &&
              posted[0][0].type == QLatin1String("image/png"), "the host hears the guest's picture, decoded");
    status = -1;
    p.guestSession->postChat(QStringLiteral("x"), [&status](int s) { status = s; }, {{QStringLiteral("image/jpeg"), mine}});
    check(pumpUntil([&status] { return status >= 0; }) && status == 400, "bytes that are not of their type are 400");

    p.hostSession->shareChat(std::nullopt);
    status = -1;
    p.guestSession->fetchChatImage(id, [&status](int s, QByteArray) { status = s; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 404, "once sharing stops the picture is 404");
    p.hostSession->chatAnswered(asker);
    for (const auto& c : links) QObject::disconnect(c);
  }

}  // namespace pairsession
