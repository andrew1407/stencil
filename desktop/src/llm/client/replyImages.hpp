#pragma once
// The pictures and clips a model reply carries (llm-providers.md §6.6): each wire's image and video parts, checked against
// providers.json → replyImages into the canonical { mediaType, data }; the rest dropped and counted.
// Browser twin: browser/js/llm/replyImages.js.
#include "LlmClient.hpp"

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace stencil::llm {

  struct ReplyImageCaps {
    int maxCount = 0;
    qint64 maxBytes = 0;
    qint64 maxClipBytes = 0;   // a clipTypes type's cap in place of maxBytes
    int maxSide = 0;   // px per side, checked where a surface decodes the picture
    qint64 maxPixels = 0;   // px in all, checked beside maxSide
    QStringList mediaTypes;
    QStringList clipTypes;
    QStringList mp4Brands;   // the ftyp major brands an MP4 may carry
  };
  const ReplyImageCaps& replyImageCaps();
  // Past `maxSide` on either side or `maxPixels` in all: dropped at decode (llm-chat §14.4).
  inline bool pastReplyImageSize(int width, int height, int maxSide, qint64 maxPixels) {
    return width > maxSide || height > maxSide || qint64(width) * height > maxPixels;
  }

  // The allowed type whose signature the base64 payload starts with; "" for none.
  QString sniffReplyImage(const QString& b64);
  // A clip (GIF, MP4, WebM) rather than a still picture (llm-chat §14.6).
  bool isClipType(const QString& mediaType);
  // One candidate → the canonical image, or nullopt; a declared type must agree with the bytes.
  std::optional<ChatImage> replyImageOf(const QString& declared, const QJsonValue& data);
  // A data: URL candidate; any other URL is never fetched (model output is data).
  std::optional<ChatImage> replyImageOfUrl(const QJsonValue& url);

  // `wire`'s candidates in reply order (nullopt = unreadable, counted as dropped).
  QVector<std::optional<ChatImage>> replyImageParts(const QString& wire, const QJsonObject& reply);
  // At most maxCount kept in order into `r.images`; every other candidate counts in `r.dropped`.
  void keepReplyImages(const QVector<std::optional<ChatImage>>& candidates, LlmReply& r);

  // openai-compat content as text: the string, or its text parts joined; nullopt when neither.
  std::optional<QString> openaiText(const QJsonValue& content);

}  // namespace stencil::llm
