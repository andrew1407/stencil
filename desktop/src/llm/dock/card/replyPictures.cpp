#include "replyPictures.hpp"
#include "chatPictures.hpp"
#include "modalChrome.hpp"   // insetModalSpinText
#include "replyClip.hpp"
#include "replyImages.hpp"
#include "replyPictureView.hpp"
#include "scrubBar.hpp"

#include <QBuffer>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    QPushButton* pictureButton(const QString& text, const QString& name, QWidget* card) {
      auto* b = new QPushButton(text, card);
      b->setObjectName(name);
      b->setCursor(Qt::PointingHandCursor);
      return b;
    }

    // The card's words: the dropped line is their last, rewritten as the count grows.
    void recountDropped(QWidget* card, int before, int now) {
      for (QLabel* l : card->findChildren<QLabel*>()) {
        if (!l->property("chatRole").isValid()) continue;
        QString text = l->property("chatBody").toString();
        const QString old = QStringLiteral("⚠ ") + llm::droppedPicturesNote(before);
        const QString line = QStringLiteral("⚠ ") + llm::droppedPicturesNote(now);
        if (before > 0 && text.endsWith(old)) text.replace(text.size() - old.size(), old.size(), line);
        else text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + line;
        l->setText(text);
        l->setProperty("chatBody", text);
        l->show();
        remeasureChatCard(l);
        return;
      }
    }

    // §14.6: play/pause left of the scrub bar across the clip's width, then the Frame field, all driving the clip.
    ReplyClip* addClipControls(QWidget* card, QVBoxLayout* lay, ReplyPictureView* view, const llm::ReplyPicture& pic,
                               QList<QWidget*>& parts) {
      auto* scrubBox = new QWidget(card);
      scrubBox->setObjectName(QStringLiteral("chatClipScrubRow"));
      auto* scrubRow = new QHBoxLayout(scrubBox);
      scrubRow->setContentsMargins(0, 0, 0, 0);
      scrubRow->setSpacing(6);
      auto* play = new PlayButton(scrubBox);
      auto* scrub = new QSlider(Qt::Horizontal, scrubBox);
      makeScrubBar(scrub);
      scrubRow->addWidget(play);
      scrubRow->addWidget(scrub, 1);
      lay->addWidget(scrubBox);
      auto* rowBox = new QWidget(card);
      rowBox->setObjectName(QStringLiteral("chatClipFrameRow"));
      auto* row = new QHBoxLayout(rowBox);
      row->setContentsMargins(0, 0, 0, 0);
      row->setSpacing(6);
      auto* label = new QLabel(QStringLiteral("Frame"), rowBox);
      auto* frame = new QSpinBox(rowBox);
      frame->setObjectName(QStringLiteral("chatClipFrame"));
      label->setBuddy(frame);
      row->addWidget(label);
      row->addWidget(frame);
      row->addStretch(1);
      lay->addWidget(rowBox);
      insetModalSpinText(rowBox);
      parts << scrubBox << rowBox;
      return new ReplyClip(pic, llm::replyImageCaps().maxSide, view, play, scrub, frame);
    }
  }  // namespace

  ReplyPictureStrip::ReplyPictureStrip(QWidget* card, QVector<llm::ReplyPicture> pictures, ReplyPictureActions actions,
                                       int dropped)
      : QObject(card), pictures(std::move(pictures)), actions(std::move(actions)), dropped(dropped) {
    setObjectName(QStringLiteral("chatReplyPictures"));
  }

  int ReplyPictureStrip::pictureAt(const QPoint& globalPos) const {
    int first = -1;
    for (int i = 0; i < views.size(); ++i) {
      const QWidget* v = views[i];
      if (!v || gone.value(i)) continue;
      if (first < 0) first = i;
      if (QRect(v->mapToGlobal(QPoint(0, 0)), v->size()).contains(globalPos)) return i;
    }
    return first;
  }

  void ReplyPictureStrip::addView(QWidget* view, ReplyClip* clip, const QList<QWidget*>& widgets) {
    const int i = int(views.size());
    views << view;
    clips << clip;
    gone << false;
    QList<QPointer<QWidget>> held;
    for (QWidget* w : widgets) held << w;
    parts << held;
    if (!clip) return;
    if (clip->isDropped()) return dropClip(i);
    connect(clip, &ReplyClip::unplayable, this, [this, i] { dropClip(i); });
  }

  void ReplyPictureStrip::dropClip(int i) {
    if (gone.value(i, true)) return;
    gone[i] = true;
    for (const QPointer<QWidget>& w : parts[i])
      if (w) w->hide();
    if (QWidget* card = qobject_cast<QWidget*>(parent())) recountDropped(card, dropped, dropped + 1);
    ++dropped;
  }

  llm::ReplyPicture ReplyPictureStrip::actionable(int i) const {
    const ReplyClip* clip = clips.value(i);
    if (!clip) return pictures.value(i);
    llm::ReplyPicture still{clip->currentFrame(), QByteArray(), QStringLiteral("image/png")};
    if (still.image.isNull()) return still;
    QBuffer buf(&still.bytes);
    buf.open(QIODevice::WriteOnly);
    still.image.save(&buf, "PNG");
    return still;
  }

  void ReplyPictureStrip::download(int i, bool frame) const {
    const llm::ReplyPicture pic = frame ? actionable(i) : pictures.value(i);
    if (pic.bytes.isEmpty() || !actions.savePath) return;
    const QString ext = llm::pictureExtension(pic.mediaType);
    const QString name = actions.downloadName ? actions.downloadName() : QString::fromUtf8(llm::GENERATED_IMAGE);
    const QString title = frame ? QStringLiteral("Download current frame")
                          : clips.value(i) ? QStringLiteral("Download video") : QStringLiteral("Download picture");
    const QString path = actions.savePath(title, name + QLatin1Char('.') + ext,
                                          QStringLiteral("%1 (*.%2)").arg(ext.toUpper(), ext));
    if (path.isEmpty()) return;
    QFile f(path);
    const bool ok = f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(pic.bytes) == pic.bytes.size();
    f.close();
    if (!ok) f.remove();
    if (actions.downloaded) actions.downloaded(ok, path);
  }

  void addReplyPictures(QWidget* card, const QVector<llm::ReplyPicture>& pictures, const ReplyPictureActions& actions,
                        int dropped) {
    auto* lay = card ? qobject_cast<QVBoxLayout*>(card->layout()) : nullptr;
    if (!lay || pictures.isEmpty()) return;
    for (QLabel* l : card->findChildren<QLabel*>())
      if (l->property("chatRole").isValid() && l->property("chatBody").toString().isEmpty()) l->hide();
    auto* strip = new ReplyPictureStrip(card, pictures, actions, dropped);
    for (int i = 0; i < pictures.size(); ++i) {
      if (lay->count() > 0) lay->addSpacing(6);
      auto* view = new ReplyPictureView(pictures[i].image, card);
      lay->addWidget(view);
      QList<QWidget*> parts{view};
      ReplyClip* clip = pictures[i].isClip() ? addClipControls(card, lay, view, pictures[i], parts) : nullptr;
      auto* row = new QHBoxLayout;
      row->setSpacing(6);
      QPushButton* open = pictureButton(QStringLiteral("Open && replace"), QStringLiteral("chatPictureOpen"), card);
      QPushButton* save = pictureButton(QStringLiteral("Save a copy"), QStringLiteral("chatPictureSave"), card);
      QObject::connect(open, &QPushButton::clicked, strip, [strip, i] {
        const llm::ReplyPicture pic = strip->actionable(i);
        if (!pic.image.isNull() && strip->getActions().openReplace) strip->getActions().openReplace(pic);
      });
      QObject::connect(save, &QPushButton::clicked, strip, [strip, i] {
        const llm::ReplyPicture pic = strip->actionable(i);
        if (!pic.image.isNull() && strip->getActions().saveCopy) strip->getActions().saveCopy(pic);
      });
      row->addWidget(open);
      row->addWidget(save);
      row->addStretch(1);
      lay->addLayout(row);
      parts << open << save;
      strip->addView(view, clip, parts);
    }
    // Twice: the first pass caps the card, the second measures the pictures at that cap.
    for (int pass = 0; pass < 2; ++pass) {
      for (QWidget* v : card->findChildren<QWidget*>(QStringLiteral("chatReplyPicture"))) v->updateGeometry();
      remeasureChatCard(card->findChild<QWidget*>(QStringLiteral("chatReplyPicture")));
    }
  }

}  // namespace stencil::gui
