#include "colorDragParts.hpp"
#include "dropSpots.hpp"
#include <QAbstractButton>
#include <QApplication>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTableWidget>
#include <memory>
#include <optional>

namespace stencil::support {

  using namespace colorDragParts;

  QColor colorToApply(const ColorSwatch& source, const ColorSwatch& target) {
    const QColor s = source.read ? source.read() : QColor();
    if (!s.isValid() || s.alpha() == 0) return {};
    const QColor t = target.read ? target.read() : QColor();
    QColor c = s;
    c.setAlpha(source.alpha && target.alpha ? s.alpha() : (target.alpha && t.isValid() ? t.alpha() : 255));
    return c;
  }

  namespace colorDragParts {
    QHash<QWidget*, Cells>& tables() {
      static QHash<QWidget*, Cells> registry;
      return registry;
    }

    std::optional<Spot> cellSpot(const Cells& cells, int row, int column) {
      if (!cells.table || row < 0 || column < 0) return std::nullopt;
      ColorSwatch s = cells.at(row, column);
      if (!s.read) return std::nullopt;
      return Spot{cells.table->cellWidget(row, column), std::move(s), row, column};
    }
  }  // namespace colorDragParts

  namespace {
    constexpr int CHIP_PX = 22;
    constexpr int CHECKER_PX = 4;

    // The colour riding beside the pointer, over a checkerboard so a translucent one reads as one.
    class ColorChip : public QWidget {
     public:
      ColorChip(QWidget* window, const QColor& color) : QWidget(window), color(color) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        resize(CHIP_PX, CHIP_PX);
        show();
      }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF box = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        QPainterPath shape;
        shape.addRoundedRect(box, 6, 6);
        p.setClipPath(shape);
        for (int y = 0; y < height(); y += CHECKER_PX)
          for (int x = 0; x < width(); x += CHECKER_PX)
            p.fillRect(x, y, CHECKER_PX, CHECKER_PX, (x + y) / CHECKER_PX % 2 ? QColor(200, 200, 200) : QColor(Qt::white));
        p.fillRect(rect(), color);
        p.setClipping(false);
        p.setPen(QPen(palette().color(QPalette::Base), 2));
        p.drawRoundedRect(box, 6, 6);
        p.setPen(QPen(palette().color(QPalette::Mid), 1));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
      }

     private:
      QColor color;
    };

    QHash<QWidget*, ColorSwatch>& chips() {
      static QHash<QWidget*, ColorSwatch> registry;
      return registry;
    }
    QHash<QWidget*, ColorArea>& areas() {
      static QHash<QWidget*, ColorArea> registry;
      return registry;
    }
    QHash<QObject*, std::function<void(bool)>>& watchers() {
      static QHash<QObject*, std::function<void(bool)>> registry;
      return registry;
    }
    void tellWatchers(bool on) {
      for (const auto& w : QList<std::function<void(bool)>>(watchers().values())) w(on);
    }
    QHash<QWidget*, ColorZone>& zones() {
      static QHash<QWidget*, ColorZone> registry;
      return registry;
    }

    // Every swatch that could take a drop now; under a modal, only the ones in the source's window.
    QList<Spot> liveSpots(const QWidget* from) {
      const bool modal = QApplication::activeModalWidget() != nullptr;
      const auto reachable = [&](const QWidget* w) { return !modal || w->window() == from->window(); };
      QList<Spot> out;
      for (auto c = chips().constBegin(); c != chips().constEnd(); ++c)
        if (Spot s{c.key(), *c}; reachable(c.key()) && s.live()) out << s;
      for (auto t = tables().constBegin(); t != tables().constEnd(); ++t) {
        if (!t->table || !reachable(t->table)) continue;
        for (int r = 0; r < t->table->rowCount(); ++r)
          for (int col = 0; col < t->table->columnCount(); ++col)
            if (const std::optional<Spot> s = cellSpot(*t, r, col);
                s && s->live() && !s->glow->visibleRegion().isEmpty())
              out << *s;
      }
      return out;
    }

    // Every other swatch is a target, one already showing the colour too; hovered, each previews the colour it would take.
    void addSwatches(QList<DropSpot>& out, const Spot& source, const QWidget* owner) {
      for (const Spot& t : liveSpots(owner)) {
        const QColor to = t.glow != source.glow ? colorToApply(source.swatch, t.swatch) : QColor();
        if (!to.isValid()) continue;
        const ColorSwatch sw = t.swatch;
        // One showing it already is kept: lit, no preview, and its drop changes, selects and saves nothing.
        if (const QColor was = sw.read ? sw.read() : QColor(); was.isValid() && was.alpha() > 0 && was.rgba() == to.rgba()) {
          out << DropSpot{t.glow, {}, {}, {}};
          continue;
        }
        out << DropSpot{t.glow, [sw, to] { if (sw.preview) sw.preview(to); }, [sw] { if (sw.unpreview) sw.unpreview(); },
                        [sw, to] { sw.apply(to); }};
      }
    }

    void addZones(QList<DropSpot>& out, const QColor& c, const QWidget* owner) {
      for (auto z = zones().constBegin(); z != zones().constEnd(); ++z) {
        const ColorZone zone = *z;
        if ((zone.wanted && !zone.wanted(c)) || !spotReachable(z.key(), owner)) continue;   // `wanted` may place it
        out << DropSpot{z.key(), [zone, c] { if (zone.show) zone.show(c); }, zone.hide,
                        [zone, c] { if (zone.apply) zone.apply(c); }};
      }
    }
  }  // namespace

  IconDragHooks colorDragParts::colorHooks(std::function<std::optional<Spot>()> lift, QWidget* owner,
                                           std::function<ColorArea(const Spot&)> areaOf) {
    return spotDragHooks(owner, [lift, owner, areaOf]() -> std::optional<SpotLift> {
      const std::optional<Spot> s = lift();
      if (!s || !s->live() || s->swatch.read().alpha() == 0) return std::nullopt;
      const QColor c = s->swatch.read();
      SpotLift out;
      out.chip = new ColorChip(owner->window(), c);
      QObject::connect(out.chip, &QObject::destroyed, [] { tellWatchers(false); });   // the chip goes with the drag
      tellWatchers(true);
      wearGhostLook(out.chip);
      addSwatches(out.spots, *s, owner);
      addZones(out.spots, c, owner);
      // Only lit at the start while `wanted` holds; checked last, as the swatches may stand inside it.
      const ColorArea area = areaOf ? areaOf(*s) : ColorArea{};
      if (area.area && (!area.wanted || area.wanted()))
        if (QWidget* a = area.area()) out.spots << DropSpot{a, area.show, area.hide, area.apply};
      return out;
    });
  }

  void installColorDrag(QAbstractButton* chip, ColorSwatch swatch, ColorArea area) {
    if (!chip) return;
    chips().insert(chip, swatch);
    areas().insert(chip, std::move(area));
    QObject::connect(chip, &QObject::destroyed, [chip] {
      chips().remove(chip);
      areas().remove(chip);
    });
    installIconDrag(chip, colorHooks([chip] { return std::optional<Spot>(Spot{chip, chips().value(chip)}); }, chip,
                                     [chip](const Spot&) { return areas().value(chip); }));
  }

  void setColorPreview(QWidget* chip, std::function<void(const QColor&)> preview, std::function<void()> unpreview) {
    if (auto c = chips().find(chip); c != chips().end()) {
      c->preview = std::move(preview);
      c->unpreview = std::move(unpreview);
    }
  }

  void setColorArea(QWidget* chip, ColorArea area) {
    if (chips().contains(chip)) areas().insert(chip, std::move(area));
  }

  void watchColorDrags(QObject* owner, std::function<void(bool)> on) {
    if (!owner) return;
    watchers().insert(owner, std::move(on));
    QObject::connect(owner, &QObject::destroyed, [owner] { watchers().remove(owner); });
  }

  void installColorZone(QWidget* zone, ColorZone z) {
    if (!zone) return;
    zones().insert(zone, std::move(z));
    QObject::connect(zone, &QObject::destroyed, [zone] { zones().remove(zone); });
  }

}  // namespace stencil::support
