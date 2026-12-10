#include "iconMotion.hpp"

#include "../skin/SkinLookStrategy.hpp"

#include <QIconEngine>
#include <QMenu>
#include <QPainter>

namespace stencil::gui {

  namespace {
    // A menu row's pose on its action, and only there: while marked, IconMotionFilter keeps a bound toolbar button's own
    // glyph through this and every other ActionChanged (a tooltip, a state sync), which Qt hands it whatever blocks changed().
    void poseRow(QAction* act, const QIcon& icon, bool posed) {
      act->setProperty(ROW_POSED_PROPERTY, true);
      {
        const QSignalBlocker block(act);   // no theme repaint per frame
        act->setIcon(icon);
      }
      act->setProperty(ROW_POSED_PROPERTY, posed);
    }
  }  // namespace

  // A posed frame behind one fixed QIcon: the frame changes, the icon (and so the button's size hint) never does.
  class FrameIconEngine : public QIconEngine {
   public:
    explicit FrameIconEngine(const QIcon& frame) : frame(frame) {}
    void paint(QPainter* p, const QRect& r, QIcon::Mode mode, QIcon::State state) override { frame.paint(p, r, Qt::AlignCenter, mode, state); }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return frame.pixmap(size, mode, state); }
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
      return frame.pixmap(size, scale, mode, state);
    }
    QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return frame.actualSize(size, mode, state); }
    QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override { return frame.availableSizes(mode, state); }
    QIconEngine* clone() const override { return new FrameIconEngine(frame); }
    QString key() const override { return QStringLiteral("stencilFrame"); }
    QIcon frame;
  };

  IconMotionRunner::IconMotionRunner(QAbstractButton* btn, const IconRequest& req,
                                     const IconMotionSpec* spec,
                                     const QVector<IconMotionPart>* parts) : QObject(btn), btn(btn), req(req), spec(spec), parts(parts) {
    setObjectName(QString::fromLatin1(ICON_MOTION_ANIM_NAME));
    anim = new QVariantAnimation(this);
    anim->setStartValue(0.0);
    anim->setEndValue(0.0);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& v) { paint(v.toDouble()); });
    connect(anim, &QVariantAnimation::finished, this, [this] {
      elapsed = anim->endValue().toDouble();
      if (elapsed <= 0.0 || !this->spec->hold) restPaint();
    });
  }


  // Hold eases out to the pose; a settle plays once and is spent until the pointer leaves.
  void IconMotionRunner::enter() {
    if (spec->hold) { run(spec->totalMs); return; }
    if (spent) return;
    spent = true;
    elapsed = 0;
    run(spec->totalMs);
  }


  void ActionIconMotionRunner::enter() {
    if (spec->hold) { run(spec->totalMs); return; }
    if (spent) return;
    spent = true;
    elapsed = 0;
    run(spec->totalMs);
  }

  // A hold eases back on the same curve; a settle is CANCELLED, the way the browser's
  // animation-name reverting off :hover drops its glyph straight back to the base style.
  void IconMotionRunner::leave() {
    if (spec->hold) run(0);
    else rest();
  }


  void ActionIconMotionRunner::leave() {
    if (spec->hold) run(0);
    else rest();
  }

  // The cached QIcon, so the next hover can trace it to its glyph again — and re-armed, so
  // that hover plays its settle afresh.
  void IconMotionRunner::rest() {
    spent = false;
    restPaint();
  }

  // A posed frame carries no greyed variant (paint builds it only while disabled), so a button
  // greyed under a held pose, or after a click spin put a frame back, would keep live ink.
  void IconMotionRunner::refresh() {
    if (running()) return;   // the next frame is drawn in the new state anyway
    if (spec->hold && elapsed > 0.0) paint(elapsed);
    else restPaint();
  }

  void ActionIconMotionRunner::rest() {
    spent = false;
    restPaint();
  }

  void IconMotionRunner::restPaint() {
    anim->stop();
    elapsed = 0;
    if (!btn || hasTakenOver()) return;   // a theme flip already put a proper glyph there
    if (frames && btn->icon().cacheKey() != framesKey) return;   // a repaint put the rest glyph back already
    btn->setIcon(restIcon.isNull() ? themedIcon(req.name, req.color, req.size, req.dpr, req.gap) : restIcon);
  }

  void ActionIconMotionRunner::restPaint() {
    anim->stop();
    elapsed = 0;
    if (!act || hasTakenOver()) return;   // a theme flip already put a proper glyph there
    poseRow(act, themedIcon(req.name, req.color, req.size, req.dpr, req.gap), false);
  }

  void IconMotionRunner::run(double target) {
    anim->stop();
    const double from = elapsed;
    if (qFuzzyCompare(from + 1, target + 1)) { paint(target); return; }
    anim->setStartValue(from);
    anim->setEndValue(target);
    // Linear: the shaping lives per part, in poseAt()'s easings.
    anim->setDuration(std::max(1, support::motionMs(int(std::abs(target - from)))));
    anim->start();
  }


  void ActionIconMotionRunner::run(double target) {
    anim->stop();
    const double from = elapsed;
    if (qFuzzyCompare(from + 1, target + 1)) { paint(target); return; }
    anim->setStartValue(from);
    anim->setEndValue(target);
    anim->setDuration(std::max(1, support::motionMs(int(std::abs(target - from)))));
    anim->start();
  }

  // A frame WE painted is never a registered themedIcon.
  bool IconMotionRunner::hasTakenOver() const {
    IconRequest now;
    return btn && iconRequestForKey(btn->icon().cacheKey(), &now)
           && (now.name != req.name || now.color != req.color || now.size != req.size);
  }

  bool ActionIconMotionRunner::hasTakenOver() const {
    IconRequest now;
    return act && iconRequestForKey(act->icon().cacheKey(), &now)
           && (now.name != req.name || now.color != req.color || now.size != req.size);
  }

  void IconMotionRunner::paint(double elapsed) {
    this->elapsed = elapsed;
    if (!btn) return;
    // A face mid-swap already owns this glyph — step out.
    if (faceSwapping(btn) || hasTakenOver()) { anim->stop(); return; }
    const QString posed = iconMotionMarkup(req.name, *spec, *parts, elapsed);
    // A disabled control renders the Disabled variant, so only then is it built.
    const QIcon frame = posedIcon(posed, req, req.color, /*withDisabled=*/!btn->isEnabled());
    if (frames && btn->icon().cacheKey() == framesKey) {
      frames->frame = frame;
      btn->update();
      return;
    }
    restIcon = btn->icon();
    frames = new FrameIconEngine(frame);
    btn->setIcon(QIcon(frames));
    framesKey = btn->icon().cacheKey();
  }

  namespace {
    // The skin's hot-row ink while the row is a menu's active one; otherwise the request's own.
    QColor rowInk(const QAction* act, const QColor& rest) {
      const QColor hot = support::skinLook().hotRowGlyph();
      if (!hot.isValid()) return rest;
      for (QObject* o : act->associatedObjects())
        if (const auto* m = qobject_cast<const QMenu*>(o); m && m->activeAction() == act) return hot;
      return rest;
    }
  }  // namespace

  void ActionIconMotionRunner::paint(double elapsed) {
    this->elapsed = elapsed;
    if (!act) return;
    if (hasTakenOver()) { anim->stop(); return; }
    const QString posed = iconMotionMarkup(req.name, *spec, *parts, elapsed);
    // A disabled row renders the Disabled variant, so only then is it built.
    poseRow(act, posedIcon(posed, req, rowInk(act, req.color), /*withDisabled=*/!act->isEnabled()), true);
  }


  ActionIconMotionRunner::ActionIconMotionRunner(QAction* act, const IconRequest& req,
                                                 const IconMotionSpec* spec,
                                                 const QVector<IconMotionPart>* parts) : QObject(act), act(act), req(req), spec(spec), parts(parts) {
    setObjectName(QString::fromLatin1(ICON_MOTION_ANIM_NAME));
    anim = new QVariantAnimation(this);
    anim->setStartValue(0.0);
    anim->setEndValue(0.0);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& v) { paint(v.toDouble()); });
    connect(anim, &QVariantAnimation::finished, this, [this] {
      elapsed = anim->endValue().toDouble();
      if (elapsed <= 0.0 || !this->spec->hold) restPaint();
    });
  }
}  // namespace stencil::gui
