// The painted CSS the feelstencil and playstencil skins lay (support/cssShadow/, feelstencil/lift, onTile, studio,
// playstencil/words): a box-shadow against its erf integral, a blurred text-shadow under a run of words, the floor's
// breath on the exact ease-in-out, the lower-case titles, the glyph in the tile's ink, the lifted wide and chosen
// tiles, the keyboard's outline and the light redrawn at the display's rate.
#include "../../../src/support/cssShadow/box.hpp"
#include "../../../src/support/cssShadow/rounded.hpp"
#include "../../../src/support/feelstencil/sheet.hpp"
#include "../../../src/support/feelstencil/studio.hpp"
#include "../../../src/support/playstencil/words.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QTabBar>
#include <QTabWidget>
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

void checkFeelStencilTiles(QApplication& app);   // feelstencilTiles.cpp
void checkSkinFocusAndTabs();                     // skinFocus.cpp

namespace {
  // cubic-bezier(.42, 0, .58, 1) at progress x, its time found by bisection on x(t): the curve CSS draws.
  double cssEaseInOut(double x) {
    const auto at = [](double a, double b, double t) { return 3 * (1 - t) * (1 - t) * t * a + 3 * (1 - t) * t * t * b + t * t * t; };
    double lo = 0, hi = 1;
    for (int i = 0; i < 60; ++i) (at(0.42, 0.58, (lo + hi) / 2) < x ? lo : hi) = (lo + hi) / 2;
    return at(0, 1, (lo + hi) / 2);
  }

  // A label that paints its own words through the text-shadow engine.
  class ShadowedLabel : public QLabel {
   public:
    using QLabel::QLabel;
    QVector<TextShadow> layers;
    QRect within;
    bool inside = false;

   protected:
    bool event(QEvent* e) override {
      if (e->type() == QEvent::Paint && !inside) {
        inside = true;
        const bool done = paintWithTextShadow(this, static_cast<QPaintEvent*>(e), layers, within);
        inside = false;
        if (done) return true;
      }
      return QLabel::event(e);
    }
  };
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("a box-shadow, exact:\n");
  {
    const double whole = [] { double s = 0; for (int x = -60; x < 160; ++x) s += cssShadowProfile(x + 0.5, 100, 26); return s; }();
    check(std::abs(whole - 100) < 0.01 && std::abs(cssShadowProfile(50, 100, 26) - 1) < 1e-3 &&
              std::abs(cssShadowProfile(0, 100, 26) - 0.5) < 1e-9, "the blur keeps the box's area, the edge at half, the middle full");
    QImage img(240, 200, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const QRectF box(40, 40, 160, 100);
    {
      QPainter p(&img);
      paintCssShadow(p, box, {QPointF(0, 10), 26, 0, QColor(0, 0, 0, 61)});
    }
    bool exact = true;
    for (const QPoint at : {QPoint(120, 150), QPoint(120, 162), QPoint(30, 100), QPoint(205, 60), QPoint(10, 175)}) {
      const double want = 61 * cssShadowProfile(at.x() + 0.5 - box.left(), box.width(), 26) * cssShadowProfile(at.y() + 0.5 - box.top() - 10, box.height(), 26);
      if (std::abs(qAlpha(img.pixel(at)) - want) > 1) { exact = false; std::printf("       (%d,%d): %d, want %.2f\n", at.x(), at.y(), qAlpha(img.pixel(at)), want); }
    }
    check(exact, "--fl-shadow 0 10px 26px: every pixel the two erf profiles' product, to a level");
    check(qAlpha(img.pixel(120, 90)) == 0, "…and none under the box");
    QImage spread(60, 60, QImage::Format_ARGB32_Premultiplied);
    spread.fill(Qt::transparent);
    {
      QPainter p(&spread);
      paintCssShadow(p, QRectF(20, 20, 20, 20), {QPointF(), 0, 3, QColor(0, 0, 0, 255)});
    }
    check(qAlpha(spread.pixel(17, 30)) == 255 && qAlpha(spread.pixel(16, 30)) == 0 && cssShadowCacheSize() >= 2, "a spread with no blur: a hard band");
  }

  std::printf("a box-shadow round a rounded box:\n");
  {
    check(cssSpreadRadius(8, 4) == 12 && std::abs(cssSpreadRadius(2, 4) - 5.5) < 1e-9 && cssSpreadRadius(0, 4) == 0,
          "the spread radius: r + s, a corner sharper than the spread keeping part of its edge, a square one square");
    QImage square(320, 240, QImage::Format_ARGB32_Premultiplied), round(320, 240, QImage::Format_ARGB32_Premultiplied);
    square.fill(Qt::transparent);
    round.fill(Qt::transparent);
    const QRectF glass(60, 50, 200, 120);
    {
      QPainter p(&square);
      paintCssShadow(p, glass, {QPointF(0, 10), 28, 0, QColor(0, 0, 0, 56)});
      QPainter q(&round);
      paintCssShadow(q, glass, {QPointF(0, 10), 28, 0, QColor(0, 0, 0, 56), 12});
    }
    const int mid = qAlpha(round.pixel(160, 185)), flat = qAlpha(square.pixel(160, 185));
    std::printf("       mid edge %d (square %d), in the corner %d, under %d\n", mid, flat, qAlpha(round.pixel(61, 51)), qAlpha(round.pixel(160, 110)));
    check(std::abs(mid - flat) <= 1, "--ps-shadow 0 10px 28px, 12px corners: along a side the square's erf profile, to a level");
    check(qAlpha(round.pixel(61, 51)) > 0 && qAlpha(square.pixel(61, 51)) == 0 && qAlpha(round.pixel(160, 110)) == 0 &&
              qAlpha(round.pixel(282, 120)) < qAlpha(square.pixel(282, 120)) + 2,
          "the shadow shows past the rounded corner, never under the body");
    QImage big(900, 700, QImage::Format_ARGB32_Premultiplied);
    big.fill(Qt::transparent);
    {
      QPainter p(&big);
      paintCssShadow(p, QRectF(60, 50, 760, 560), {QPointF(0, 10), 28, 0, QColor(0, 0, 0, 56), 12});
    }
    check(std::abs(qAlpha(big.pixel(440, 625)) - flat) <= 1, "a wide box stretches its one middle column: the same side");
    // The definition summed by brute force: the rounded box's coverage at 0.05px steps times the two Gaussians.
    const double sigma = 6, side = 40, r = 10, inset = 20;
    const auto inside = [&](double u, double v) {
      const double cx = std::clamp(u, r, side - r), cy = std::clamp(v, r, side - r);
      return (u - cx) * (u - cx) + (v - cy) * (v - cy) <= r * r;
    };
    const std::vector<float> got = roundedShadowAlpha(80, 80, side, side, r, inset, sigma);
    double worst = 0;
    for (const QPoint at : {QPoint(20, 20), QPoint(14, 17), QPoint(22, 25), QPoint(10, 10), QPoint(28, 18), QPoint(62, 63)}) {
      const double x = at.x() + 0.5 - inset, y = at.y() + 0.5 - inset, d = 0.05;
      double ref = 0;
      for (double v = d / 2; v < side; v += d) {
        const double gy = std::exp(-(y - v) * (y - v) / (2 * sigma * sigma));
        for (double u = d / 2; u < side; u += d)
          if (inside(u, v)) ref += gy * std::exp(-(x - u) * (x - u) / (2 * sigma * sigma));
      }
      ref *= d * d / (2 * 3.14159265358979323846 * sigma * sigma);
      worst = std::max(worst, std::abs(got[size_t(at.y() * 80 + at.x())] - ref) * 255);
    }
    std::printf("       corners off the brute-force integral by %.3f of a level\n", worst);
    check(worst <= 1, "a rounded corner: the coverage convolved with the Gaussian, to within one alpha level");
  }

  std::printf("the floor breathes on CSS's ease-in-out:\n");
  {
    double worst = 0;
    for (int i = 0; i <= 90; ++i) {
      const qint64 ms = qint64(i) * FL_BREATHE_MS / 90;
      const double u = double(ms % FL_BREATHE_MS) / FL_BREATHE_MS;
      const double want = u < 0.5 ? cssEaseInOut(u * 2) : 1 - cssEaseInOut(u * 2 - 1);
      worst = std::max(worst, std::abs(flBreath(ms) - want));
    }
    std::printf("       worst %.2e\n", worst);
    check(worst < 1e-4, "fl-breathe's two halves on cubic-bezier(.42, 0, .58, 1), solved for time, not a cosine");
  }

  std::printf("a text-shadow under the words:\n");
  {
    QWidget host;
    host.resize(160, 60);
    auto* label = new ShadowedLabel(QStringLiteral("Shadowed"), &host);
    label->setGeometry(10, 10, 140, 40);
    label->setStyleSheet(QStringLiteral("color: black; background: white; font-size: 20px;"));
    label->layers = {{QPointF(0, 2), 4, QColor(255, 0, 0)}};
    const QImage shot = host.grab().toImage();
    int faint = 0, red = 0;
    for (int y = 0; y < shot.height(); ++y)
      for (int x = 0; x < shot.width(); ++x) {
        const QColor c = shot.pixelColor(x, y);
        red += c.red() > c.green() + 30;
        faint += c.red() > c.green() + 2 && c.red() < c.green() + 40;
      }
    std::printf("       %d red, %d faint\n", red, faint);
    check(red > 0 && faint > 20 && textShadowCacheSize() > 0, "a blurred red copy under the black words, kept for the next paint");
    auto* rows = new ShadowedLabel(QStringLiteral("Upper row\nLower row"), &host);
    rows->setGeometry(10, 0, 140, 60);
    rows->setStyleSheet(QStringLiteral("color: black; background: white; font-size: 16px;"));
    rows->layers = {{QPointF(0, 2), 0, QColor(255, 0, 0)}};
    rows->within = QRect(0, 0, 140, 30);
    label->hide();
    const QImage two = host.grab().toImage();
    int upper = 0, lower = 0;
    for (int y = 0; y < two.height(); ++y)
      for (int x = 0; x < two.width(); ++x)
        if (const QColor c = two.pixelColor(x, y); c.red() > c.green() + 60) (y < 30 ? upper : y > 36 ? lower : upper) += 1;
    std::printf("       %d upper, %d lower\n", upper, lower);
    check(upper > 0 && lower == 0, "a menu's hot row alone: only the run inside it takes the copies");
    setSkin(Skin::PLAYSTENCIL);
    QLabel title, section;
    title.setObjectName("modalTitle");
    section.setObjectName("modalSection");
    const QVector<TextShadow> shine = playStencilWordShadow(&title), drop = playStencilWordShadow(&section);
    check(shine.size() == 2 && shine.last().blur == 6 && drop.size() == 1 && drop.first().blur == 3 && drop.first().at == QPointF(0, 1),
          "playstencil: a title on --ps-shine, a section on --ps-drop 0 1px 3px");
    setSkin(Skin::DEFAULT);
  }

  std::printf("lower case:\n");
  {
    setSkin(Skin::FEELSTENCIL);
    app.setStyleSheet(buildFeelStencilStylesheet(false, QStringLiteral("grass")));
    QWidget host;
    QVector<QLabel*> titles;
    for (const char* name : {"modalTitle", "modalSection", "chatHeaderTitle", "panelSectionHeader"}) {
      titles << new QLabel(QStringLiteral("Settings Title"), &host);
      titles.last()->setObjectName(name);
    }
    auto* tabs = new QTabWidget(&host);
    tabs->setObjectName("oiTabs");
    tabs->addTab(new QWidget, QStringLiteral("File"));
    auto* other = new QTabBar(&host);
    other->setObjectName("selectionTabBar");
    host.ensurePolished();
    bool lower = true;
    for (QLabel* l : titles) { l->ensurePolished(); lower = lower && l->font().capitalization() == QFont::AllLowercase; }
    tabs->tabBar()->ensurePolished();
    other->ensurePolished();
    check(lower && tabs->tabBar()->font().capitalization() == QFont::AllLowercase && titles.first()->text() == "Settings Title",
          "a window's title, its sections, the chat's title, a menu's caption and the open-image pivots print lower case");
    check(other->font().capitalization() != QFont::AllLowercase, "…the points panel's tabs as written");
    app.setStyleSheet(QString());
    bool back = true;
    for (QLabel* l : titles) back = back && l->font().capitalization() == QFont::MixedCase;
    check(back, "…given back as the skin's sheet goes");
    setSkin(Skin::DEFAULT);
  }

  checkFeelStencilTiles(app);
  checkSkinFocusAndTabs();
  return failures ? 1 : 0;
}
