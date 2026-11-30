#include "ToolbarLookBoard.hpp"
#include "iconSet.hpp"
#include "motionPrefs.hpp"

#include <QFrame>
#include <QPainter>
#include <QVariantAnimation>

// The ＋ tile: an item dropped on it starts a new section. As tall as its row; lit in the accent while an item is
// over it, and while an item is carried its ＋ beats. Browser twin: css/components/settings/toolbarLook.css .tl-new,
// .tl-drop-into and @keyframes tlPlusBeat.
namespace stencil::gui {

  namespace {
    constexpr int TILE_PX = 64;          // browser .tl-new min-width/min-height
    constexpr int GLYPH_PX = 18;         // browser icon('plus', { size: 18 })
    constexpr double BEAT_SCALE = 1.35;  // browser tlPlusBeat 50%
    constexpr int BEAT_MS = 1800;        // browser tlPlusBeat 1.8s
    constexpr double RADIUS_PX = 6;      // browser .tl-new border-radius
    constexpr double EDGE_PX = 2;        // browser .tl-new border: 2px dashed, lit or not, as the drop gap's
    constexpr double IDLE_OPACITY = 0.35;   // browser .tl-dragging-section .tl-new

    // Painted whole, as the browser draws it: QSS `dashed` is Qt's long dash, not the browser's. The ＋ is scaled
    // in the paint so the beat is smooth, not whole-pixel steps.
    class PlusTile : public QFrame {
     public:
      explicit PlusTile(QWidget* parent) : QFrame(parent) {
        setObjectName("tlNew");
        setMinimumSize(TILE_PX, TILE_PX);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);   // the row's height (browser align-items: stretch)
        beat = new QVariantAnimation(this);
        beat->setKeyValues({{0.0, 1.0}, {0.5, BEAT_SCALE}, {1.0, 1.0}});
        beat->setEasingCurve(QEasingCurve::InOutSine);
        beat->setLoopCount(-1);
        QObject::connect(beat, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
          glyphScale = v.toDouble();
          update();
        });
      }

      void setState(bool hot, bool idle, bool carrying) {
        setProperty("hot", hot);
        setProperty("idle", idle);
        const bool beats = carrying && !idle && !support::motionReduced();   // over the tile too
        if (beats && beat->state() != QAbstractAnimation::Running) {
          beat->setDuration(support::motionMs(BEAT_MS));
          beat->start();
        } else if (!beats) {
          beat->stop();
          glyphScale = 1.0;
        }
        update();
      }

     protected:
      void paintEvent(QPaintEvent*) override {
        const bool hot = property("hot").toBool();
        const QColor accent = palette().color(QPalette::Highlight);
        QColor outline = palette().color(QPalette::WindowText);   // %UI_OUTLINE%: the text at a quarter
        outline.setAlphaF(0.25);
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (property("idle").toBool()) p.setOpacity(IDLE_OPACITY);
        const QRectF box = QRectF(rect()).adjusted(EDGE_PX / 2, EDGE_PX / 2, -EDGE_PX / 2, -EDGE_PX / 2);
        if (hot) {
          QColor tint = accent;
          tint.setAlphaF(0.14);   // browser color-mix(accent 14%)
          p.setPen(Qt::NoPen);
          p.setBrush(tint);
          p.drawRoundedRect(box, RADIUS_PX, RADIUS_PX);
        }
        QPen dash(hot ? accent : outline, EDGE_PX);
        dash.setDashPattern({3.0, 3.0});   // in pen widths: a browser dashed border, three widths on and three off
        p.setPen(dash);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(box, RADIUS_PX, RADIUS_PX);
        const QColor ink = hot ? accent : palette().color(QPalette::PlaceholderText);   // browser --text-muted, --accent lit
        const int big = qCeil(GLYPH_PX * BEAT_SCALE);
        const QPixmap glyph = themedIcon("plus", ink, big).pixmap(QSize(big, big), devicePixelRatioF());
        const double px = GLYPH_PX * glyphScale;
        p.drawPixmap(QRectF(width() / 2.0 - px / 2, height() / 2.0 - px / 2, px, px), glyph, glyph.rect());
      }

     private:
      QVariantAnimation* beat = nullptr;   // the ＋ growing and shrinking while an item is carried
      double glyphScale = 1.0;
    };
  }  // namespace

  QWidget* ToolbarLookBoard::buildPlus() {
    auto* plus = new PlusTile(this);
    plus->setToolTip(tr("Drag an icon here to start a new section"));
    return plus;
  }

  // `hot` an item is over it, `idle` a section is carried (it steps back), else an item carried makes its ＋ beat.
  void ToolbarLookBoard::setPlusState(bool hot, bool idle) {
    if (auto* tile = dynamic_cast<PlusTile*>(plusTile.data())) tile->setState(hot, idle, gap && dragKind == QLatin1String("item"));
  }

}  // namespace stencil::gui
