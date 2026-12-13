#include "generatedPictures.hpp"
#include "replyImages.hpp"

#include <QBuffer>
#include <QHash>
#include <QImageReader>
#include <QRegularExpression>
#include <QSet>
#include <optional>

namespace stencil::llm {

  namespace {
    // The reader's header size first, so a picture past the cap is never decoded whole. A GIF shows its first
    // frame until it plays; a video decodes in its player, which drops it there (replyClip.cpp).
    std::optional<ReplyPicture> decoded(const ChatImage& img, int maxSide, qint64 maxPixels) {
      ReplyPicture pic{QImage(), QByteArray::fromBase64(img.data), img.mediaType};
      if (img.mediaType.startsWith(QLatin1String("video/"))) return pic;
      QBuffer buf(&pic.bytes);
      buf.open(QIODevice::ReadOnly);
      QImageReader reader(&buf);
      const QSize head = reader.size();
      if (head.isValid() && pastReplyImageSize(head.width(), head.height(), maxSide, maxPixels)) return std::nullopt;
      pic.image = reader.read();
      buf.close();
      const QSize got = pic.image.size();
      if (pic.image.isNull() || pastReplyImageSize(got.width(), got.height(), maxSide, maxPixels)) return std::nullopt;
      return pic;
    }

    QString sourceOf(const QString& project, const QString& base) {
      const QString p = project.trimmed();
      return p.isEmpty() ? base.trimmed() : p;
    }
  }  // namespace

  SettledPictures settleReplyPictures(const QVector<ChatImage>& images, int maxSide, qint64 maxPixels) {
    SettledPictures out;
    for (const ChatImage& img : images) {
      if (std::optional<ReplyPicture> pic = decoded(img, maxSide, maxPixels)) out.pictures << *pic;
      else ++out.dropped;
    }
    return out;
  }

  QString droppedPicturesNote(int n) {
    if (n <= 0) return QString();
    return QStringLiteral("%1 picture%2 from the model %3 dropped (unsupported or too large)")
        .arg(n)
        .arg(n == 1 ? QString() : QStringLiteral("s"), n == 1 ? QStringLiteral("was") : QStringLiteral("were"));
  }

  QString pictureExtension(const QString& mediaType) {
    static const QHash<QString, QString> EXTENSIONS = {
        {QStringLiteral("image/jpeg"), QStringLiteral("jpg")}, {QStringLiteral("image/webp"), QStringLiteral("webp")},
        {QStringLiteral("image/gif"), QStringLiteral("gif")},   {QStringLiteral("video/mp4"), QStringLiteral("mp4")},
        {QStringLiteral("video/webm"), QStringLiteral("webm")},
    };
    return EXTENSIONS.value(mediaType, QStringLiteral("png"));
  }

  QString generatedName(const QString& project, const QString& base) {
    const QString from = sourceOf(project, base);
    return from.isEmpty() ? QString::fromUtf8(GENERATED_IMAGE) : QStringLiteral("%1 (generated)").arg(from);
  }

  QString generatedDescription(const QString& project, const QString& base) {
    const QString from = sourceOf(project, base);
    return from.isEmpty() ? QString() : QStringLiteral("Generated from \"%1\"").arg(from);
  }

  QString freeGeneratedName(const QString& wanted, const QStringList& taken) {
    QSet<QString> names;
    for (const QString& n : taken) names.insert(n.trimmed().toLower());
    const QString base = wanted.trimmed();
    if (!names.contains(base.toLower())) return base;
    for (int n = 2;; ++n) {
      const QString candidate = QStringLiteral("%1 %2").arg(base).arg(n);
      if (!names.contains(candidate.toLower())) return candidate;
    }
  }

  QVector<PictureDestination> pictureDestinations(const QStringList& servers, const QString& hostAddress,
                                                  const QString& hostName) {
    using Kind = PictureDestination::Kind;
    QVector<PictureDestination> out{{Kind::LOCAL, QString(), QStringLiteral("Locally")}};
    static const QRegularExpression scheme(QStringLiteral("^https?://"), QRegularExpression::CaseInsensitiveOption);
    for (const QString& url : servers) {
      QString label = url;
      label.remove(scheme);
      while (label.endsWith(QLatin1Char('/'))) label.chop(1);
      out.push_back({Kind::SERVER, url, label.isEmpty() ? url : label});
    }
    if (!hostAddress.isEmpty())
      out.push_back({Kind::HOST, hostAddress, hostName.isEmpty() ? QStringLiteral("Paired host") : hostName});
    return out;
  }

  PictureDestination homeDestination(const QVector<PictureDestination>& live, const QString& address) {
    if (!address.isEmpty())
      for (const PictureDestination& d : live)
        if (d.address == address) return d;
    return live.isEmpty() ? PictureDestination{PictureDestination::Kind::LOCAL, QString(), QStringLiteral("Locally")}
                          : live.first();
  }

  QString savedPictureNotice(const QString& name, const PictureDestination& dest, bool open) {
    using Kind = PictureDestination::Kind;
    const QString onHost = dest.kind == Kind::HOST ? QStringLiteral("the host ") : QString();
    const QString where =
        dest.kind == Kind::LOCAL ? QStringLiteral("locally") : QStringLiteral("on %1%2").arg(onHost, dest.label);
    return QStringLiteral("%1 “%2” %3").arg(open ? QStringLiteral("Saved and opened") : QStringLiteral("Saved"), name, where);
  }

}  // namespace stencil::llm
