// ChatShare's pictures (contracts/pair/pair-contract.md §6c): as host a row's, PNG-encoded and held by the
// pairing under the ids its entry names; as guest its composer's, posted with the message, and each entry's,
// read from the host onto the card. Browser twin: browser/js/llm/chat/pairChat.js.
#include "ChatShare.hpp"
#include "ChatDock.hpp"
#include "PairController.hpp"
#include "MediaLoader.hpp"
#include "chatPictures.hpp"
#include "rowWork.hpp"

#include <QBuffer>
#include <QLabel>
#include <algorithm>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QByteArray pngOf(const QImage& img) {
      QByteArray bytes;
      QBuffer buf(&bytes);
      buf.open(QIODevice::WriteOnly);
      img.save(&buf, "PNG");
      return bytes;
    }
  }  // namespace

  QList<pair::PairChatImageRef> ChatShare::shareImages(const QList<QImage>& images) {
    QList<pair::PairChatImageRef> refs;
    for (const QImage& img : images.mid(0, pair::config().caps.maxChatImages)) {
      const QString id = img.isNull() ? QString() : pairing->addChatImage({QStringLiteral("image/png"), pngOf(img)});
      if (!id.isEmpty()) refs.append({id, QStringLiteral("image/png")});
    }
    return refs;
  }

  // A guest's message waits its turn in order; its pictures, a peer's bytes, decode on the pool under the cap.
  void ChatShare::takePost(Post post, const QList<pair::PairChatImage>& images) {
    post.serial = ++posts;
    post.ready = images.isEmpty();
    queue.append(post);
    if (post.ready) return drain();
    support::runOnPool<QList<QImage>>(this, [images] {
      QList<QImage> decoded;
      for (const pair::PairChatImage& i : images)
        if (const QImage img = decodeCapped(i.bytes); !img.isNull()) decoded << img;
      return decoded;
    }, [this, serial = post.serial](QList<QImage> decoded) {
      for (Post& p : queue) {
        if (p.serial != serial) continue;
        p.images = decoded;
        p.ready = true;
      }
      drain();
    });
  }

  // The message goes with the composer's pictures, which it clears as a send does; past the caps it stays put.
  bool ChatShare::postShared(const QString& text) {
    const pair::Caps& caps = pair::config().caps;
    QList<pair::PairChatImage> pics;
    const QList<QImage> staged = dock->attachedImages();
    const QStringList names = dock->attachedImageNames();
    for (qsizetype i = 0; i < staged.size(); ++i) {
      const QImage& img = staged.at(i);
      const bool fits = !img.isNull() && img.width() <= caps.maxChatImageSide && img.height() <= caps.maxChatImageSide &&
                        qint64(img.width()) * img.height() <= caps.maxChatImagePixels;
      if (!fits) {   // §6c: what the host would refuse is refused here, saying why
        const QString name = i < names.size() && !names.at(i).isEmpty() ? names.at(i) : tr("A picture");
        dock->appendNote(tr("%1 is over %2 px a side or %3 megapixels, or its size is unreadable, so it cannot go to the "
                            "host's shared chat.").arg(name).arg(caps.maxChatImageSide).arg(qRound64(caps.maxChatImagePixels / 1e6)));
        if (!dock->hasComposerText()) dock->setComposerText(text);
        return true;
      }
      pics.append({QStringLiteral("image/png"), pngOf(img)});
    }
    const bool over = pics.size() > caps.maxChatImages ||
                      std::any_of(pics.begin(), pics.end(), [&caps](const auto& p) { return p.bytes.size() > caps.maxChatImageBytes; });
    if (over) {
      dock->appendNote(tr("The host takes at most %1 pictures of %2 MB each — remove some and send again.")
                           .arg(caps.maxChatImages).arg(caps.maxChatImageBytes / (1024 * 1024)));
      if (!dock->hasComposerText()) dock->setComposerText(text);
      return true;
    }
    dock->clearAttachments();
    QPointer<ChatShare> self(this);
    pairing->postChat(text, pics, [self](int status) {
      if (self && status != 202 && self->dock) self->dock->appendNote(tr("The host did not take the message."));
    });
    return true;
  }

  // §6c: the host's pictures shown here hold at most caps.maxChatImageStore bytes; past it the oldest show as gone.
  void ChatShare::holdPicture(const QPointer<QLabel>& place, qint64 bytes) {
    held.append({place, bytes});
    heldBytes += bytes;
    while (heldBytes > pair::config().caps.maxChatImageStore && held.size() > 1) {
      const auto [old, size] = held.takeFirst();
      heldBytes -= size;
      if (old) emptyPicturePlace(old, tr("The host no longer holds this picture."));
    }
  }

  void ChatShare::showPictures(QWidget* card, const QList<pair::PairChatImageRef>& refs, bool above) {
    const QList<QPointer<QLabel>> places = addPicturePlaces(card, int(refs.size()), above);
    for (qsizetype i = 0; i < places.size(); ++i) {
      const QString type = refs.at(i).type;
      pairing->fetchChatImage(refs.at(i).id, [this, place = places.at(i), type](int status, const QByteArray& bytes) {
        if (!place) return;
        const bool fits = status == 200 && bytes.size() <= pair::config().caps.maxChatImageBytes && pair::chatPictureOk(type, bytes);
        if (fits) holdPicture(place, bytes.size());
        // A peer's bytes: decoded on the pool under the cap every picture is opened with.
        support::runOnPool<QImage>(this, [fits, bytes] { return fits ? decodeCapped(bytes) : QImage(); },
                                   [place, status](QImage img) {
          if (!place) return;
          if (!img.isNull()) return fillPicturePlace(place, img);
          emptyPicturePlace(place, status == 404 ? tr("The host no longer holds this picture.") : tr("This picture could not be shown."));
        });
      });
    }
  }

}  // namespace stencil::gui
