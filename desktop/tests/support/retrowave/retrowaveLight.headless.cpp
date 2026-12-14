// The retrowave light (support/retrowave/faces, glow, lamps): each surface's state as the browser's box-shadows draw
// it, the cached 9-slice that paints it (bounded, a hit reused), the three flicker curves of tokens.css, the lamps' pick
// (frames take their share, a modal window only its own) and their timers given back on stop.
#include "../../../src/support/retrowave/faces.hpp"
#include "../../../src/support/retrowave/frames.hpp"
#include "../../../src/support/retrowave/glow.hpp"
#include "../../../src/support/retrowave/ground.hpp"
#include "../../../src/support/retrowave/tabs/partLights.hpp"
#include "../../../src/support/retrowave/lamps.hpp"
#include "../../../src/support/retrowave/rows/rowGlow.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QDialog>
#include <QImage>
#include <QListView>
#include <QStringListModel>
#include <QStyledItemDelegate>
#include <QMainWindow>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QToolBar>
#include <QToolButton>
#include <cmath>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  bool near(double a, double b, double eps = 0.01) { return std::abs(a - b) < eps; }
  // A strip with one hovered tab, its light `hover` of the way come.
  struct HoveredTab : QWidget, RwLitParts {
    double hover = 0;
    QVector<RwPartLight> rwPartLights() const override { return {{QRect(30, 20, 80, 30), hover, false}}; }
  };
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  const RetrowaveTokens dark = retrowaveTokens(QColor("#7c3aed"), true), light = retrowaveTokens(QColor("#7c3aed"), false);

  std::printf("the faces (tiles.css, glow.css, backdrop.css, windows.css):\n");
  {
    const RwFace rest = rwFace(WidgetKind::TILE, {}, dark);
    check(rest.fill == dark.tile && rest.outer.size() == 1 && near(rest.outer[0].blur, 8) && near(rest.outer[0].color.alphaF(), 0.75) &&
              rest.inset.size() == 1 && near(rest.inset[0].blur, 9) && rest.inset[0].inset, "a tile at rest: 8px out at 75%, 9px in at 30%");
    RwState hover;
    hover.hover = true;
    const RwFace hot = rwFace(WidgetKind::TILE, hover, dark);
    check(hot.fill == rwMix(dark.a, 0.18, dark.tile) && hot.ring == dark.a && hot.outer.size() == 2 && near(hot.outer[1].blur, 30),
          "hovered, it burns brighter: a ring, 12px and 30px of light");
    check(near(rwFace(WidgetKind::TILE, {}, light).outer[0].blur, 8 * 0.55), "by day the light reaches half as far");
    RwState surge;
    surge.on = 1.35;
    check(near(rwFace(WidgetKind::FRAME, surge, dark).outer[1].blur, 30 * 1.35), "a surge past 1 reaches further");
    RwState dip;
    dip.on = 0.25;
    check(near(rwFace(WidgetKind::FRAME, dip, dark).border.alphaF(), 0.35 + 0.65 * 0.25), "a dip dims the tube with its light");
    RwState dead;
    dead.disabled = true;
    const RwFace off = rwFace(WidgetKind::TILE, dead, dark);
    check(off.outer.isEmpty() && off.inset.isEmpty() && off.fill.alpha() == 0, "a dead control is an unlit outline");
    RwState danger;
    danger.danger = true;
    check(rwFace(WidgetKind::TILE, danger, dark).border.rgb() == dark.danger.rgb(), "danger burns red");
    check(rwFace(WidgetKind::FIELD, {}, dark).outer.isEmpty(), "a field at rest casts no light");
    const RwFace win = rwFace(WidgetKind::WINDOW, {}, dark);
    check(win.topBorder.rgb() == dark.b.rgb() && win.fill == dark.panel, "a window is topped in the deeper shade");
  }

  std::printf("the 9-slice light:\n");
  {
    QImage a(400, 300, QImage::Format_ARGB32_Premultiplied), b(400, 300, QImage::Format_ARGB32_Premultiplied);
    a.fill(Qt::black);
    b.fill(Qt::black);
    const RwFace frame = rwFace(WidgetKind::FRAME, {}, dark);
    const int before = rwShadowCacheSize();
    { QPainter p(&a); paintShadows(p, QRect(60, 40, 200, 150), frame.radius, frame.outer); }
    { QPainter p(&b); paintShadows(p, QRect(60, 40, 280, 220), frame.radius, frame.outer); }
    check(rwShadowCacheSize() == before + 1, "two frames of different sizes share one slice");
    check(QColor(a.pixel(55, 80)).red() > 30 && QColor(a.pixel(120, 80)).red() == 0, "the light lies outside the box, none inside");
    check(QColor(b.pixel(200, 35)).red() > 30 && near(QColor(b.pixel(200, 35)).red(), QColor(b.pixel(100, 35)).red(), 3),
          "stretched along an edge, it holds its strength");
    QImage in(100, 60, QImage::Format_ARGB32_Premultiplied);
    in.fill(Qt::black);
    { QPainter p(&in); paintShadows(p, QRect(0, 0, 100, 60), 8, rwFace(WidgetKind::TILE, {}, dark).inset); }
    check(QColor(in.pixel(2, 30)).red() > QColor(in.pixel(50, 30)).red(), "an inset light is brightest at the rim");
    for (int i = 0; i < 400; ++i) {
      QPainter p(&a);
      paintShadows(p, QRect(10, 10, 40 + i % 50, 30), 8, {{8.0 + i, QColor(255, 0, 0)}});
    }
    check(rwShadowCacheSize() <= 160, "the cache is bounded");
  }

  std::printf("the lamps (lamps.js, tokens.css):\n");
  {
    check(near(rwFlickerOn(0, 0), 1) && near(rwFlickerOn(0, 0.22), 0.25) && near(rwFlickerOn(0, 0.48), 1.35) && near(rwFlickerOn(0, 1), 1),
          "rwFlicker: a dip and a swell, back to rest");
    check(near(rwFlickerOn(1, 0.5), 0.1) && near(rwFlickerOn(1, 0.8), 1.4) && near(rwFlickerOn(2, 0.52), 0.2), "the fade and the stutter");
    check(near(rwFlickerOn(0, 0.11), 0.625, 0.02), "eased in-out between keys: the midpoint is the mean");
    check(rwPickLamp({}, 0.1, 0.5) == -1, "an empty pool lights nothing");
    check(rwPickLamp({false, true, false}, 0.1, 0.9) == 1 && rwPickLamp({false, true, false}, 0.5, 0.9) == 2,
          "a frame takes its share of the picks; past it, any tube");
    QMainWindow win;
    win.resize(400, 300);
    auto* bar = new QToolBar(&win);
    bar->setObjectName(QStringLiteral("mainToolbar"));
    win.addToolBar(bar);
    QVector<QToolButton*> buttons;
    for (int i = 0; i < 6; ++i) buttons << static_cast<QToolButton*>(bar->widgetForAction(bar->addAction(QString::number(i))));
    win.show();
    check(RetrowaveFrames::kindOf(bar) == WidgetKind::FRAME && RetrowaveFrames::kindOf(buttons[0]) == WidgetKind::TILE, "the kinds");
    int repaints = 0;
    const auto isFrame = [](QWidget* w) { return RetrowaveFrames::kindOf(w) == WidgetKind::FRAME; };
    bool front = false;
    RetrowaveLamps asleep(&app, {[](QWidget*) {}, isFrame, [&front] { return front; }});
    asleep.offer(bar);
    asleep.wake();
    check(!asleep.beating(), "an app in the background arms no flicker");
    front = true;
    emit app.applicationStateChanged(Qt::ApplicationActive);
    check(asleep.beating(), "back in front, the beat is armed again");
    front = false;
    emit app.applicationStateChanged(Qt::ApplicationInactive);
    check(!asleep.beating(), "sent to the background, the beat stops");
    RetrowaveLamps lamps(&app, {[&](QWidget*) { ++repaints; }, isFrame, [] { return true; }});
    lamps.offer(bar);
    for (QToolButton* b : buttons) lamps.offer(b);
    check(lamps.poolSize() == 7 && lamps.beating(), "the painted tubes make the pool, the beat armed");
    for (int i = 0; i < 6; ++i) lamps.flickerNow();
    check(lamps.litCount() == RW_MAX_LIT, "at most three burn at once");
    QDialog modal(&win);
    modal.setModal(true);
    auto* inside = new QPushButton(QStringLiteral("ok"), &modal);
    modal.show();
    lamps.stop();
    lamps.offer(inside);
    QWidget* picked = lamps.flickerNow();
    check(!QApplication::activeModalWidget() || picked == inside, "while a window blocks the app, only its tubes flicker");
    modal.hide();
    const int before = repaints;
    lamps.stop();
    check(lamps.litCount() == 0 && !lamps.beating() && repaints > before, "stop relights every tube and clears the beat");
    auto* gone = new QToolButton(&win);
    lamps.offer(gone);
    const int pooled = lamps.poolSize();
    delete gone;
    lamps.flickerNow();
    lamps.stop();
    check(lamps.poolSize() == pooled - 1, "a destroyed tube leaves the pool");
  }
  std::printf("a hovered tab's light (tiles.css .oi-tab:hover):\n");
  {
    HoveredTab tab;
    const auto lightAt = [&](double hover) {
      tab.hover = hover;
      QImage img(140, 70, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      paintPartLights(p, &tab, QPoint(0, 0), dark);
      return qAlpha(img.pixel(70, 16));   // just above the tab: its outer light
    };
    const int full = lightAt(1.0), slices = rwShadowCacheSize();
    const int half = lightAt(0.5), quarter = lightAt(0.25);
    check(rwShadowCacheSize() == slices, "the fade reuses the one light painted fainter: no slice per eased step");
    check(full > 0 && std::abs(2 * half - full) <= 2 && std::abs(4 * quarter - full) <= 4, "…its strength the hover's share, to rounding");
  }
  {   // glow.css's lit rows: a rest, hover and chosen text-shadow per face, painted cached over a list's rows
    const RetrowaveTokens night = retrowaveTokens(QColor("#7c3aed"), true), day = retrowaveTokens(QColor("#7c3aed"), false);
    const double k = rwGlowK(night, 1);
    const QVector<RwShadow> hover = rwRowGlow(RwRowState::HOVER, night), chosen = rwRowGlow(RwRowState::CHOSEN, night);
    check(hover.size() == 2 && hover[0].blur == 3 && hover[1].blur == 10 * k && hover[1].color == night.a, "a hovered row: 3px + 10px of the neon");
    check(chosen.size() == 2 && chosen[1].color == night.b, "…a chosen one in the second neon");
    const QVector<RwShadow> rest = rwRowGlow(RwRowState::REST, night);
    check(rest.size() == 1 && rest[0].blur == 6 * k && near(rest[0].color.alphaF(), 0.65), "…a resting one 6px at 65%");
    check(rwRowGlow(RwRowState::HOVER, day).size() == 1 && rwRowGlow(RwRowState::HOVER, day)[0].blur == 1 &&
              near(rwRowGlow(RwRowState::HOVER, day)[0].color.alphaF(), 0.35) && rwRowGlow(RwRowState::CHOSEN, day).size() == 1, "…and the day face's own");
    QStringListModel words(QStringList{"Solid", "Dashed", "Dotted"});
    QListView list;
    list.setObjectName(QStringLiteral("searchComboList"));
    list.setModel(&words);
    list.resize(160, 120);
    list.selectionModel()->select(words.index(0), QItemSelectionModel::Select);
    QImage img(list.viewport()->size(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
      QPainter p(&img);
      paintRowGlows(p, list.viewport(), night);
    }
    const QRect row = list.visualRect(words.index(1));
    int lit = 0;
    for (int x = 0; x < img.width(); ++x) lit += qAlpha(img.pixel(x, row.center().y())) > 0;
    const int inks = rwRowInkCacheSize();
    {
      QPainter p(&img);
      paintRowGlows(p, list.viewport(), night);
    }
    check(lit > 10 && inks >= 3 && rwRowInkCacheSize() == inks, "a list's rows glow, each row's ink cached and a repaint reuses it");
    for (int i = 0; i < 200; ++i) {
      words.setStringList({QString::number(i)});
      QPainter p(&img);
      paintRowGlows(p, list.viewport(), night);
    }
    check(rwRowInkCacheSize() <= 96, "…the cache bounded however many rows pass");
    const auto options = list.findChildren<QStyledItemDelegate*>(QStringLiteral("rwRowOptions"), Qt::FindDirectChildrenOnly);
    check(options.size() == 1, "…one row-option reader per list, however many paints");
    QPointer<QStyledItemDelegate> reader = options.value(0);
    { QListView gone; reader->setParent(&gone); }
    check(reader.isNull(), "…owned by its list, gone with it");
  }
  return failures ? 1 : 0;
}
