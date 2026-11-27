#pragma once
// The shared chat's events (contracts/pair/pair-contract.md §6c): one entry as the wire carries it, the host
// building it, a guest validating `chat` and `chatEntry` before acting, and a message's pictures both ways.
// Browser twin: browser/js/net/pair/chat.js (chatEntryOf, pictureSize and pictureOk too).
#include "PairConfig.hpp"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QSize>
#include <QString>
#include <optional>

namespace stencil::net::pair {

  // A picture's bytes and its type, one of chat.imageTypes.
  struct PairChatImage {
    QString type;
    QByteArray bytes;
  };
  // An entry's picture as the wire names it: the id its host serves it under (chat.imageIdPattern) and its type.
  struct PairChatImageRef {
    QString id;
    QString type;
  };

  struct PairChatEntry {
    qint64 id = 0;        // 1 to chat.maxEntryId; a later entry with the same id replaces it
    QString role;         // `user` or `assistant`
    QString text;
    QString by;           // the sender's name on a `user` entry, else empty
    bool pending = false;
    QList<PairChatImageRef> images;   // oldest first, at most caps.maxChatImages
  };

  bool isChatImageId(const QString& id);
  bool isChatImageType(const QString& type);
  // Bytes that start with their type's signature: PNG, JPEG or WebP.
  bool chatImageSigned(const QString& type, const QByteArray& bytes);
  // A picture's size as its header declares it (PNG IHDR, a JPEG frame header, WebP VP8/VP8L/VP8X), or
  // invalid; ok when signed and within caps.maxChatImageSide and caps.maxChatImagePixels (§6c, either end).
  QSize chatPictureSize(const QString& type, const QByteArray& bytes);
  bool chatPictureOk(const QString& type, const QByteArray& bytes, const Caps& caps = config().caps);

  // The wire `chatEntry`: words cut to caps.maxChatChars, pictures to caps.maxChatImages; `by` only on a user entry.
  QJsonObject chatEntryMessage(const PairChatEntry& e);
  // A guest's reading: `on` set for a valid chat event, `ready` for a valid chatStatus (whether the host's
  // assistant answers), `entry` filled for a valid entry; false to drop it.
  bool chatEventOf(const QJsonObject& e, std::optional<bool>& on, std::optional<bool>& ready, PairChatEntry& entry);

  // A `POST /pair/chat` body under `caps` (§6): '' with `text` trimmed and `images` decoded, else why it is refused.
  QString chatPostOf(const QByteArray& body, const Caps& caps, QString& text, QList<PairChatImage>& images);
  // What a guest posts: `text`, and each picture as `{type, data}` with `data` its bytes in base64.
  QByteArray chatPostBody(const QString& text, const QList<PairChatImage>& images);

}  // namespace stencil::net::pair
