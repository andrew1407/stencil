#pragma once
// A reply's pictures on its assistant bubble (llm-chat.md §14): each at the bubble's width under its words
// with Open & replace and Save a copy below it (§14.1), a clip with its frame controls (§14.6), and the menu's
// Download and Save image as project rows (§14.2). Browser twin: browser/js/ui/chat/row/pictureActions.js.
#include "generatedPictures.hpp"

#include <QColor>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QVector>
#include <functional>

class QAction;
class QMenu;
class QWidget;

namespace stencil::gui {

  class ReplyClip;

  // What a picture's buttons and rows do; the window fills them (app/setup/WindowAssemblyPictures.cpp).
  struct ReplyPictureActions {
    std::function<QVector<llm::PictureDestination>()> destinations;   // live now, Locally first
    std::function<void(const llm::ReplyPicture&)> openReplace;
    std::function<void(const llm::ReplyPicture&)> saveCopy;
    std::function<void(const llm::ReplyPicture&, const llm::PictureDestination&, bool open)> saveAs;
    std::function<QString()> downloadName;   // §14.3's name, without its extension
    // The save-file question a download asks; "" = cancelled. A seam, so a test answers it without a dialog.
    std::function<QString(const QString& title, const QString& suggested, const QString& filter)> savePath;
    std::function<void(bool ok, const QString& path)> downloaded;
  };

  // The pictures a card shows, held by the card, for its buttons and menu to act on.
  class ReplyPictureStrip : public QObject {
    Q_OBJECT
   public:
    ReplyPictureStrip(QWidget* card, QVector<llm::ReplyPicture> pictures, ReplyPictureActions actions, int dropped);
    const QVector<llm::ReplyPicture>& getPictures() const { return pictures; }
    const ReplyPictureActions& getActions() const { return actions; }
    // The shown picture under `globalPos`, else the first shown; -1 when none is.
    int pictureAt(const QPoint& globalPos) const;
    // `parts` are what hides with the picture when its clip will not play.
    void addView(QWidget* view, ReplyClip* clip, const QList<QWidget*>& parts);
    ReplyClip* clipAt(int i) const { return clips.value(i); }
    // What a button or a save row acts on: a picture as it came, a clip's current frame as a PNG still.
    llm::ReplyPicture actionable(int i) const;
    // §14.2 Download: the bytes as they came, or (`frame`) a clip's current frame as PNG.
    void download(int i, bool frame) const;

   private:
    void dropClip(int i);

    QVector<llm::ReplyPicture> pictures;
    ReplyPictureActions actions;
    QVector<QPointer<QWidget>> views;
    QVector<ReplyClip*> clips;
    QVector<QList<QPointer<QWidget>>> parts;
    QVector<bool> gone;
    int dropped = 0;
  };

  // Lays the pictures under `card`'s words (a blank body hidden); none leaves the card alone. `dropped` is the count
  // its warning line already names, raised when a clip turns out not to play.
  void addReplyPictures(QWidget* card, const QVector<llm::ReplyPicture>& pictures, const ReplyPictureActions& actions,
                        int dropped = 0);

  // §14.2's rows above a pictured card's menu; `run(picked)` is true when it acted.
  struct ReplyPictureRows {
    std::function<bool(QAction*)> run = [](QAction*) { return false; };
  };
  ReplyPictureRows addReplyPictureRows(QMenu& menu, QWidget* card, const QPoint& globalPos, const QColor& ink);

}  // namespace stencil::gui
