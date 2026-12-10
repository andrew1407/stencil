#pragma once
// The app's own tooltip — port of #app-tooltip in browser/css/components/. Qt's
// QTipLabel cannot be animated, so QEvent::ToolTip is swallowed app-wide; Qt keeps the
// timing (SnappyTooltipStyle.hpp). Item views keep Qt's path. Q_OBJECT-free.
#include <QApplication>
#include <QCursor>
#include <QEasingCurve>
#include <QEvent>
#include <QFrame>
#include <QHelpEvent>
#include <QImage>
#include <QDeadlineTimer>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLabel>
#include <QList>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QRegion>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QtGlobal>

#include <vector>

#include "DisintegrateOverlay.hpp"
#include "modalReveal.hpp"
#include "tipContent.hpp"

namespace stencil::gui {

  // Marks a tooltip window of its own (the canvas tip): a control drag's start takes it down.
  inline constexpr const char* TIP_WINDOW_PROPERTY = "stencilTipWindow";

  // The keycaps are inline PNGs in one rich-text label, so they are LOCATED by rendering twice (as
  // is, and with the faces blanked) and diffing; each is blitted back offset.
  class TipBody : public QLabel {
   public:
    // browser: @keyframes keycapShake (css/components/) — one damped left/right flick.
    static constexpr int STOPS = 6;
    static constexpr double STOP_T[STOPS] = {0.0, 0.15, 0.38, 0.62, 0.84, 1.0};
    static constexpr double STOP_X[STOPS] = {0.0, -3.0, 3.0, -2.0, 2.0, 0.0};
    static constexpr double STOP_DEG[STOPS] = {0.0, -3.0, 3.0, -2.0, 1.5, 0.0};
    // Room round the caps for the flick (3px and 3deg each way): a cap at the label's edge was clipped (user report).
    static constexpr int SHAKE_SLACK_X = 4, SHAKE_SLACK_Y = 2;

    explicit TipBody(QWidget* parent = nullptr) : QLabel(parent) {}

    void setTip(const QString& rich);

    int capCount();
    // 0 at rest — what the tests watch.
    int capOffset() const { return dx; }

    void setShake(double t);
    void settle() { setShake(0.0); }
    // A dark rim round every cap (a menu's hovered row), the joiners between them in `joiner`; an invalid colour takes it off.
    void setRing(const QColor& ink, qreal radius, const QColor& joiner = QColor());

   protected:
    void paintEvent(QPaintEvent* e) override;

   private:
    static const QEasingCurve& ease() {  // browser: cubic-bezier(0.36, 0.07, 0.19, 0.97)
      static const QEasingCurve c = [] {
        QEasingCurve e(QEasingCurve::BezierSpline);
        e.addCubicBezierSegment(QPointF(0.36, 0.07), QPointF(0.19, 0.97), QPointF(1, 1));
        return e;
      }();
      return c;
    }

    void findCaps();
    void paintRing(QPainter& p, const QRect& r) const;
    QPixmap cut(const QRect& r, qreal dpr) const;

    QString tip;
    QList<QRect> caps;
    QList<QPixmap> pieces;
    QPixmap flat;
    bool hunted = false;
    int dx = 0;
    double deg = 0;
    QColor ring, joinInk;
    qreal ringRadius = 0;
    QPixmap joinersLit;   // `flat` in joinInk: outside the caps only the joiners are inked
  };

  class AppTooltip : public QFrame {
   public:
    static constexpr int FADE_MS = TOOLTIP_FADE_MS;   // the fallback when there is no dust
    static constexpr int MAX_TIP_WIDTH = 380;   // browser: #app-tooltip max-width
    static constexpr int SHAKE_MS = 320;    // browser: keycapShake 0.32s, one per appearance
    // The tooltip is sand too (browser js/ui/tip/controlTooltip.js), on the slowed tip clock.
    static constexpr int DUST_IN_MS = TOOLTIP_DUST_IN_MS;
    static constexpr int DUST_OUT_MS = TOOLTIP_DUST_OUT_MS;
    static constexpr int DUST_HAND_OVER_MS = TOOLTIP_HAND_OVER_MS;
    static constexpr int GAP = 15;         // cursor offset, as Qt's own tooltip uses
    static constexpr const char* OBJECT_NAME = "stencilAppTooltip";
    // A sweep re-points ONE tip (browser controlTooltip.js LEAVE_GRACE_MS / WARM_MS): the gap between two
    // controls is crossed with it up, and one just left comes back at once, unanimated. ms.
    static constexpr int LEAVE_GRACE_MS = 140;
    static constexpr int WARM_MS = 500;
    // A control crossed before the last tip landed takes it as it stands; the caps nudge once the pointer rests this long. ms.
    static constexpr int REST_MS = 250;

    explicit AppTooltip(QWidget* parent = nullptr);

    QWidget* getOwner() const { return owner.data(); }

    void showFor(QWidget* owner, const QString& text, const QPoint& globalPos,
                 const QRect& originGlobal = QRect());

    void moveTo(const QPoint& globalPos);

    void hideTip();
    // Gone at once with the dust it threw, and none shown while held off: a control drag owns the
    // pointer, and a photograph of the window must catch neither.
    void dropTip();
    void holdOff(bool isOn) { heldOff = isOn; if (isOn) dropTip(); }
    QWidget* liveDust() const { return dustFx.data(); }

    void shakeKeys();

    int shakeOffset() const { return body->capOffset(); }
    int keycapsShown() const { return body->capCount(); }
    bool shaking() const { return shake && shake->state() == QAbstractAnimation::Running; }
    bool shakePending() const { return shakeDelay && shakeDelay->isActive(); }
    bool fadingOut() const { return closing; }
    bool isRepointable() const { return isVisible() && !closing; }
    bool isWarm() const { return !warm.hasExpired(); }
    bool isRushing() const { return !settling.hasExpired(); }   // mid-sweep, faster than an entrance
    void warmFor(int ms) { warm.setRemainingTime(ms); }

   private:
    bool dust(bool shouldGather);

    void place(const QPoint& cursor);
    void settleShake();

    QTimer* getShakeDelay();

    TipBody* body = nullptr;
    QVariantAnimation* fade = nullptr;
    QVariantAnimation* shake = nullptr;
    QTimer* shakeDelay = nullptr;
    QPointer<QWidget> owner;
    bool closing = false;
    bool heldOff = false;
    QPointer<QWidget> dustFx;   // the last dust this tip threw, while it flies
    QDeadlineTimer placeHold{0};   // moveTo is refused until this lapses (the gather)
    QRect origin;   // global; invalid = the owner's centre
    QDeadlineTimer warm{0};   // a tip just left: the next one lands with no flight until this lapses
    QDeadlineTimer settling{0};   // the entrance still flying, or a rushed re-point's rest: a switch now is a rush
  };

  class AppTooltipFilter : public QObject {
   public:
    explicit AppTooltipFilter(QObject* parent = nullptr) : QObject(parent) {}

    AppTooltip* getTip();

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    void dismiss();
    void showOn(QWidget* w, const QPoint& at);

    QPointer<AppTooltip> tip;
    QTimer* leaveGrace = nullptr;   // the gap to the next control, crossed with the tip still up
    QPointer<QWidget> left;         // the control that gap began on: coming back to it is a fresh hover
    QPointer<QWidget> tracked;   // the widget this tip switched mouse tracking on for
  };

  // Rich text with a zero-width space every 18 unbroken characters: Qt breaks a line at spaces only, so a URL or
  // a long file name ran past MAX_TIP_WIDTH (browser: overflow-wrap: anywhere). Markup and entities are kept whole.
  QString softBreakLongRuns(const QString& rich);
  AppTooltipFilter* installAppTooltips();

  AppTooltip* appTooltip();

}  // namespace stencil::gui
