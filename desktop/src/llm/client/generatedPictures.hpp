#pragma once
// A reply's pictures in the chat (llm-chat.md §14): decoded under replyImages.maxSide, the dropped line,
// the §14.3 names and description, and the §14.2 destinations a picture is saved to.
// Browser twin: browser/js/llm/generatedPictures.js.
#include "LlmClient.hpp"

#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector>

namespace stencil::llm {

  inline constexpr const char* GENERATED_IMAGE = "Generated image";

  // One picture as the bubble shows it: its decoded pixels and the bytes the model sent, kept to save. A clip
  // (§14.6) holds its first frame (a GIF) or none yet (a video, decoded by its player).
  struct ReplyPicture {
    QImage image;
    QByteArray bytes;
    QString mediaType;
    bool isClip() const { return mediaType == QLatin1String("image/gif") || mediaType.startsWith(QLatin1String("video/")); }
  };
  struct SettledPictures {
    QVector<ReplyPicture> pictures;
    int dropped = 0;
  };
  // §6.6's kept images → the bubble's; one that does not decode, or decodes past `maxSide` px or `maxPixels`, is dropped.
  SettledPictures settleReplyPictures(const QVector<ChatImage>& images, int maxSide, qint64 maxPixels);
  // §14: one line however many were dropped, its count spelled per case; "" for none.
  QString droppedPicturesNote(int n);
  // The file extension a media type is saved under: png, jpg, webp, gif, mp4 or webm.
  QString pictureExtension(const QString& mediaType);

  // §14.3: `project` is the open saved project's name, `base` an open image's base name.
  QString generatedName(const QString& project, const QString& base);
  QString generatedDescription(const QString& project, const QString& base);
  // Free among `taken` by the store's rule: trimmed and case-insensitive, then `name 2`, `name 3`…
  QString freeGeneratedName(const QString& wanted, const QStringList& taken);

  struct PictureDestination {
    enum class Kind { LOCAL, SERVER, HOST };
    Kind kind = Kind::LOCAL;
    QString address;   // '' for this computer
    QString label;
  };
  // §14.2: Locally, each live server, then the paired host while this window may write there.
  QVector<PictureDestination> pictureDestinations(const QStringList& servers, const QString& hostAddress,
                                                  const QString& hostName);
  // §14.1 Save a copy: the open project's home when it is a live destination, else Locally.
  PictureDestination homeDestination(const QVector<PictureDestination>& live, const QString& address);
  // The notice that names what was saved and where.
  QString savedPictureNotice(const QString& name, const PictureDestination& dest, bool open);

}  // namespace stencil::llm
