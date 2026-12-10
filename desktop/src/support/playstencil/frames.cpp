#include "frames.hpp"

#include "sky.hpp"
#include "words.hpp"
#include "../focusRing/rings.hpp"
#include "../motionPrefs.hpp"
#include "../skin/skinMetrics.hpp"
#include "../skin/widgetKind.hpp"
#include "../vsync/FramePulse.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFocusEvent>
#include <QMainWindow>
#include <QMenu>
#include <QToolButton>
#include <QPaintEvent>
#include <QPainter>
#include <QRadioButton>

#include <algorithm>

namespace stencil::support {

  namespace {
    // The wave's frame, ms (24 a second): each repaints every glass child over it, so it never runs at the display's rate;
    // under other motion it steps at least every WAVE_HOLD_MS, a half rate still read as moving behind the 90% glass.
    constexpr qint64 WAVE_FRAME_MS = 42, WAVE_HOLD_MS = 84;
    qint64 waveMs() { return motionReduced() ? 0 : FramePulse::now() / WAVE_FRAME_MS * WAVE_FRAME_MS; }

    // tiles.css #controls-body .btn-icon: a toolbar key that is a bare glyph, never a tile (Draw and Open image are).
    bool isBareGlyph(const QWidget* w) {
      const auto* b = qobject_cast<const QToolButton*>(w);
      if (!b || b->toolButtonStyle() != Qt::ToolButtonIconOnly || isNamed(b, {"drawFaceBtn", "openImageBtn"})) return false;
      for (const QWidget* p = b->parentWidget(); p; p = p->parentWidget())
        if (isNamed(p, {"mainToolbar"})) return true;
      return false;
    }
    bool isLitWell(const QWidget* w) { return isNamed(w, {"scriptEditorWrap", "scriptMenuWrap"}); }
    // The script editor's halo frame names the well it lights: scriptEditorGlow round scriptEditorWrap.
    QWidget* litWellOf(const QWidget* frame) {
      if (!isNamed(frame, {"scriptEditorGlow", "scriptMenuGlow"})) return nullptr;
      const QString name = frame->objectName().replace(QLatin1String("Glow"), QLatin1String("Wrap"));
      return frame->findChild<QWidget*>(name, Qt::FindDirectChildrenOnly);
    }
    // tiles.css :hover: an enabled key or selector glows round its own box (--ps-glow); a menu's rows, a chip's ×,
    // a swatch, a bare check box, the modal's ✕ and the toolbar's bare glyphs (box-shadow: none) do not.
    bool isGlowKey(const QWidget* w) {
      if (w->isWindow() || !w->isEnabled() || isBareGlyph(w)) return false;
      for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        if (qobject_cast<const QMenu*>(p) || isNamed(p, {"accentPopover"})) return false;
      if (const auto* c = qobject_cast<const QComboBox*>(w)) return !c->isEditable();
      const auto* b = qobject_cast<const QAbstractButton*>(w);
      if (!b || b->property("kwChipX").toBool() || b->property("swatchColor").isValid() || isNamed(b, {"modalClosePill"})) return false;
      return !(qobject_cast<const QCheckBox*>(b) || qobject_cast<const QRadioButton*>(b)) || isNamed(b, {"formulaPill"});
    }
  }  // namespace

  // The chat's action and jump keys, a row's "…", the panel's chevron, a point's bin, the toolbar's bare glyphs (named and
  // marked as tiles.qss and look.cpp's chat sheets style them).
  bool isPlayStencilRound(const QWidget* w) {
    return isNamed(w, {"pointDelBtn", "panelCollapseBtn", "panelReopenBtn", "chatJumpBtn", "chatCardMore"}) || w->property("chatAction").toBool() ||
           isBareGlyph(w);
  }

  PlayStencilFrames::PlayStencilFrames(QObject* parent)
      : QObject(parent),
        grounds(this, {[this] { return isBeatDue(); }, [this](QWidget* g) { return waveReach(g); }, [this] { lastBeat = -1; }}) {
    // tiles.css :focus-visible: outline 1px solid --ps-ink, offset 2px, round a key's 8px or a round key's whole half;
    // a focused field drops it for --ps-glow (12px, 10 light), as the script's lit well does (ground.css).
    rings = new FocusRings(this, [](const QWidget* w) {
      const PsTokens& t = playStencilTokensNow();
      const bool well = isLitWell(w), field = isTextField(w);
      const double radius = isPlayStencilRound(w) ? std::min(w->width(), w->height()) / 2.0 : field ? 6.0 : 8.0;
      RingStyle s{well || field ? 0.0 : 1.0, 2, t.ink, radius};
      if (field || well) s.glow = CssShadow{QPointF(0, 0), t.dark ? 12.0 : 10.0, 0, t.glow, radius};
      return s;
    });
  }

  PlayStencilFrames::~PlayStencilFrames() {
    delete rings;
    releasePlayStencilWave();
  }

  bool PlayStencilFrames::eventFilter(QObject* o, QEvent* e) {
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    switch (e->type()) {
      case QEvent::Paint: {
        if (isGround(w) || isSkyShell(w) || isPointsPanel(w)) return paintOver(w, static_cast<QPaintEvent*>(e));
        const auto* menu = qobject_cast<QMenu*>(w);
        const QRect row = menu ? hotMenuRow(menu) : QRect();   // windows.css [role="menuitem"]:hover: the shine
        const QVector<TextShadow> words = menu ? (row.isEmpty() ? QVector<TextShadow>{} : playStencilShine()) : playStencilWordShadow(w);
        if (words.isEmpty()) return false;
        inside.insert(w);
        const bool painted = paintWithTextShadow(w, static_cast<QPaintEvent*>(e), words, row);
        inside.remove(w);
        return painted;
      }
      case QEvent::FocusIn: case QEvent::FocusOut:
        rings->onFocus(w, static_cast<QFocusEvent*>(e));
        return false;
      case QEvent::Enter: case QEvent::Leave:
        if (isGlowKey(w)) {
          const double radius = isPlayStencilRound(w) ? std::min(w->width(), w->height()) / 2.0 : 8.0;
          rings->setHovered(w, e->type() == QEvent::Enter, CssShadow{QPointF(0, 0), playStencilTokensNow().dark ? 12.0 : 10.0, 0, playStencilTokensNow().glow, radius});
        }
        return false;
      case QEvent::Move: case QEvent::Resize:
        rings->onGeometry(w);
        return false;
      case QEvent::DynamicPropertyChange:
        if (isGround(w)) applySkinMetrics(w);   // fullscreen: no page gap
        else if (QWidget* well = litWellOf(w)) rings->setLit(well, w->property("hovered").toBool() || w->property("focused").toBool());
        return false;
      default: return false;
    }
  }

  bool PlayStencilFrames::paintOver(QWidget* w, QPaintEvent* e) {
    inside.insert(w);
    QCoreApplication::sendEvent(w, e);
    inside.remove(w);
    QPainter p(w);
    const PsTokens& t = playStencilTokensNow();
    if (isGround(w) || isSkyShell(w)) {
      paintPlayStencilSky(p, skyArea(w), e->rect(), t, lastBeat >= 0 ? lastBeat : waveMs(), w->devicePixelRatioF());   // the beat on screen: no seam
      if (isGround(w)) paintPlayStencilGlass(p, wrapperBox(w), t);
      if (!motionReduced()) grounds.track(w);
    } else {
      paintPlayStencilGlass(p, frameBoxOf(w), t);
    }
    return true;
  }

  // The wave flows on its own frame, standing aside for other motion up to WAVE_HOLD_MS.
  bool PlayStencilFrames::isBeatDue() {
    const qint64 beat = waveMs();
    if (beat == lastBeat || !FramePulse::instance().ambientMayBeat(lastBeat, beat, WAVE_HOLD_MS)) return false;
    priorBeat = lastBeat < 0 ? beat : lastBeat;
    lastBeat = beat;
    return true;
  }

  // Only the band the wave stood on and the one it stands on now.
  QRegion PlayStencilFrames::waveReach(QWidget* ground) const {
    const QRect area = skyArea(ground);
    const QRect band = playStencilWaveBand(area.size(), lastBeat / 1000.0) | playStencilWaveBand(area.size(), priorBeat / 1000.0);
    const QRegion dirty = band.translated(area.topLeft()) & ground->rect();
    return isSkyShell(ground) ? shellGaps(ground, dirty) : dirty;
  }

}  // namespace stencil::support
