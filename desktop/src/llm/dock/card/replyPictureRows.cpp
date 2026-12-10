// §14.2's rows above a pictured reply's menu (llm-chat.md): Download picture, or for a clip Download video and
// Download current frame, then Save image as project and its "and open", each a submenu of the live places.
// Browser twin: browser/js/ui/chat/row/pictureActions.js.
#include "replyPictures.hpp"
#include "iconSet.hpp"
#include "menuIconColumn.hpp"

#include <QAction>
#include <QHash>
#include <QMenu>
#include <memory>

namespace stencil::gui {

  namespace {
    QString destinationIcon(llm::PictureDestination::Kind kind) {
      using Kind = llm::PictureDestination::Kind;
      return kind == Kind::LOCAL ? QStringLiteral("monitor") : kind == Kind::HOST ? QStringLiteral("peers")
                                                                                  : QStringLiteral("server");
    }
  }  // namespace

  ReplyPictureRows addReplyPictureRows(QMenu& menu, QWidget* card, const QPoint& globalPos, const QColor& ink) {
    ReplyPictureRows rows;
    auto* strip = card ? card->findChild<ReplyPictureStrip*>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    const int at = strip ? strip->pictureAt(globalPos) : -1;
    if (at < 0) return rows;
    const ReplyPictureActions acts = strip->getActions();
    const QVector<llm::PictureDestination> live =
        acts.destinations ? acts.destinations() : QVector<llm::PictureDestination>{};
    auto picks = std::make_shared<QHash<QAction*, std::function<void()>>>();
    const QPointer<ReplyPictureStrip> held(strip);
    const auto download = [&](const QString& title, const QString& icon, bool frame) {
      picks->insert(menu.addAction(themedIcon(icon, ink, 15), title), [held, at, frame] {
        if (held) held->download(at, frame);
      });
    };
    if (strip->clipAt(at)) {
      download(QStringLiteral("Download video"), QStringLiteral("download"), false);
      download(QStringLiteral("Download current frame"), QStringLiteral("image"), true);
    } else {
      download(QStringLiteral("Download picture"), QStringLiteral("download"), false);
    }
    // The picture is read when the row is picked: a clip's frame is the one on show then.
    const auto save = [acts, held, at](const llm::PictureDestination& d, bool open) {
      const llm::ReplyPicture pic = held ? held->actionable(at) : llm::ReplyPicture{};
      if (!pic.image.isNull() && acts.saveAs) acts.saveAs(pic, d, open);
    };
    const auto entry = [&](const QString& title, const QString& icon, bool open) {
      if (live.size() <= 1) {
        const llm::PictureDestination here = live.value(0);
        picks->insert(menu.addAction(themedIcon(icon, ink, 15), title), [save, here, open] { save(here, open); });
        return;
      }
      QMenu* sub = menu.addMenu(themedIcon(icon, ink, 15), title);
      for (const llm::PictureDestination& d : live)
        picks->insert(sub->addAction(themedIcon(destinationIcon(d.kind), ink, 15), d.label), [save, d, open] { save(d, open); });
      compactIconMenu(*sub);
    };
    entry(QStringLiteral("Save image as project"), QStringLiteral("save"), false);
    entry(QStringLiteral("Save image as project and open"), QStringLiteral("external"), true);
    rows.run = [picks](QAction* picked) {
      const auto it = picks->constFind(picked);
      if (it == picks->constEnd()) return false;
      it.value()();
      return true;
    };
    return rows;
  }

}  // namespace stencil::gui
