// The creed skin against the browser's (support/creed/*): the table, the rising sheet, the picture's sea, haze, bokeh
// and wave, and the page's sea of light hashed from browser js/ui/creed/rules.js and field.js; the crest mark, the sky's
// drift, the glyphs worn under the look, the overlay and its logoStage row.
#include "../../../src/support/creed/config.hpp"
#include "../../../src/support/creed/field.hpp"
#include "../../../src/support/creed/frames.hpp"
#include "../../../src/support/creed/icons.hpp"
#include "../../../src/support/creed/rules.hpp"
#include "../../../src/support/creed/horizon.hpp"
#include "../../../src/support/creed/sea.hpp"
#include "../../../src/support/creed/sheet.hpp"
#include "../../../src/support/creed/sky.hpp"
#include "../../../src/support/creed/inks.hpp"
#include "../../../src/support/destiny/runes/shapes.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "iconSet.hpp"
#include "logoStageRules.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <algorithm>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QPainter>
#include <QRegularExpression>
#include <QThread>
#include <cstdio>

#include "../../../src/support/menu/menuDangerRow.hpp"

#include "../../support/check.hpp"

void creedSeaKeepsItsBeat(QApplication& app);   // creedBeat.headless.cpp

using namespace stencil::support;
using stencil::support::runes::num;

namespace {
  // node over browser js/ui/creed/ (the scratch gold script): each list's numbers as JS prints them, joined.
  constexpr char SHEET_SHA[] = "4b1647771d76c44c8b19b934f7f34e3205ecd6ce3337dcec9e1f732d15d4b796";
  constexpr char SEA_SHA[] = "0608df3d0f46e8eeca483dc4c73d8df3702e293b09daeccb0b8d69b874701224";
  constexpr char HAZE_SHA[] = "ff1f79d9f9e63983af58b27e2e5cd16c309b32d19f693cdcf0259057beb15256";
  constexpr char BOKEH_SHA[] = "d5e1a27aa96ffcce1c919398fed98253243e4224230f6ec34fcba90e5aef4642";
  constexpr char WAVE_SHA[] = "b8649974e5af7b10c15ca9509355dc8f734c2e9d12e5c1c67032aeb39acdfe25";
  // Every 97th mote at 0, 3.5 and 41.25 s on 1280×800, each number to 6 places (toFixed), 'null' off the window.
  constexpr char FIELD_SHA[] = "7af682a9d29d378aa206b48194eb4593e10c28b5206732e752bc0e6a0abb3c16";
  constexpr char CREST_SHA[] = "0a15b3a752fb5b92223b0cc9e70fe6bfc32ea32edb5963aa4917abef786109f1";
  constexpr char LOGO_SHA[] = "80b5aed109c013c9e6fa744a0dfa3c19410531b6c2b56510be6cb8473fc719db";

  QByteArray sha(const QString& s) { return QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Sha256).toHex(); }
  QString discs(const QVector<CrDisc>& ds) {
    QStringList out;
    for (const CrDisc& d : ds) out << QStringList{num(d.x), num(d.y), num(d.r), num(d.alpha)}.join(',');
    return out.join(';');
  }
  bool pinned(const char* what, const QByteArray& got, const char* want) {
    if (got != want) std::printf("       %s: %s\n", what, got.constData());
    return got == want;
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the table and the picture:\n");
  {
    const CreedConfig& c = creedConfig();
    check(c.sceneVersion == 5 && c.image.width == 1024 && c.image.height == 768 && c.projectName == "Stencil Creed" &&
          c.offToast == "Secret is deactivated", "the picture's version and size, the strings");
    const SkinLook& look = skinLook(Skin::CREED);
    check(look.motionMode == "water" && look.drawing == QString("particles") && look.accent == "aqua" && look.theme == "light",
          "the word stores Aqua, Water motion, Particles drawing and the light face");
    const QVector<CrDisc> sheet = sheetDiscs(c.drift);
    check(sheet.size() == 45 && pinned("sheet", sha(discs(sheet)), SHEET_SHA), "the rising sheet's discs, each edge one repeated");
    const int w = c.image.width, h = c.image.height;
    const QVector<CrMote> sea = seaMotes(w, h);
    QStringList motes;
    for (const CrMote& m : sea) motes << QStringList{num(m.x), num(m.y), num(m.r), num(m.alpha), num(m.t), m.color}.join(',');
    check(sea.size() == 2468 && pinned("sea", sha(motes.join(';')), SEA_SHA), "the sea's motes in perspective, far ones first");
    check(pinned("haze", sha(discs(hazeBlobs(w, h))), HAZE_SHA) && pinned("bokeh", sha(discs(bokehDiscs(w, h))), BOKEH_SHA),
          "the haze and the bokeh");
    QStringList wave;
    for (const QPointF& p : wavePoints(512, 360.96, 27.6)) wave << num(p.x()) + ',' + num(p.y());
    check(wave.size() == 97 && pinned("wave", sha(wave.join(';')), WAVE_SHA), "the horizon's wave");
    const QImage pic = paintCreedImage();
    check(pic.size() == QSize(w, h) && pic.pixelColor(512, 360).lightness() > pic.pixelColor(512, 4).lightness(),
          "the picture: a bright horizon under a dark sky");
    check(pinned("crest", sha(creedCrestPaths()), CREST_SHA) && pinned("logo", sha(creedLogoArt(c.logoInner, QColor("#2563eb"))), LOGO_SHA),
          "the crest mark, its glow in the accent");
    check(!creedLogoSvg(QColor()).contains("%1") && !creedLogoSvg(QColor()).contains("%2"), "…the blue preset without an accent");
  }

  std::printf("the sea of light:\n");
  {
    const CreedField& f = creedConfig().field;
    const QVector<FieldMote> motes = fieldMotes(f);
    QStringList out;
    const auto six = [](double v) { return QString::number(v, 'f', 6); };
    for (int i = 0; i < motes.size(); i += 97)
      for (const double t : {0.0, 3.5, 41.25}) {
        const std::optional<FieldPoint> p = projectMote(motes[i], t, 1280, 800, f);
        out << (p ? QStringList{six(p->x), six(p->y), six(p->r), six(p->alpha), six(p->far)}.join(',') : QStringLiteral("null"));
      }
    check(motes.size() == 5200 && pinned("field", sha(out.join(';')), FIELD_SHA), "every mote posed as browser field.js poses it");
    check(std::abs(surfaceAt(3, 40, 2, f.waves) - 0.191866626) < 1e-9 && std::abs(runOf(70.8, f) - 0.5) < 1e-12, "the surface and the run");
    check(spriteColors(f) == QStringList{"#3b9b94", "#53b4ab", "#6cccc2", "#87e2d7", "#afeee5", "#d6f9f4"} && spriteIndex(1, f) == 5,
          "six sprites near to far");
    CreedSea seaLayer(QColor("#2f8f88"), QColor("#7fe0d4"), QColor("#eafffb"));
    const QImage& frame = seaLayer.frame(1.5, QSize(320, 200), 2.0);
    int lit = 0;
    for (int y = 0; y < frame.height(); y += 3)
      for (int x = 0; x < frame.width(); x += 3) lit += qAlpha(frame.pixel(x, y)) > 0;
    check(frame.size() == QSize(480, 300) && lit > 0, "a frame of the sea at the table's 1.5 dpr cap, lit");
    const QImage held = frame.copy();
    const QImage later = seaLayer.frame(3, QSize(320, 200), 2.0).copy();
    check(later != held && seaLayer.frame(1.5, QSize(320, 200), 2.0) == held && seaLayer.frame(1.5, QSize(160, 100), 2.0).size() == QSize(240, 150) &&
              seaLayer.frame(1.5, QSize(320, 200), 1.0).size() == QSize(320, 200),
          "the kept frame is redrawn for a new time, size or ratio, and the same again for the same");
    check(creedRise(0, 80000, 880, 14) == QPointF(0, 0) && creedRise(20000, 80000, 880, 14) == QPointF(14, -220) &&
          creedRise(60000, 80000, 880, 14) == QPointF(-14, -660), "the rising sheet sways a quarter out, one tile a loop");
  }

  std::printf("worn:\n");
  {
    setSkin(Skin::CREED);
    applyCreedLook(true);
    QIcon icon;
    check(skinLook().addIconStates(&icon, "gear", 18, 2.0, 0) && !icon.pixmap(QSize(18, 18), 2.0, QIcon::Disabled).isNull(),
          "a glyph's states: white, gold hovered, pale gold chosen, grey dead");
    const QImage dead = skinLook().toolIcon("gear", false, 18, 2.0).pixmap(QSize(18, 18), 2.0, QIcon::Disabled).toImage();
    int densest = 0;
    for (int y = 0; y < dead.height(); ++y)
      for (int x = 0; x < dead.width(); ++x) densest = std::max(densest, qAlpha(dead.pixel(x, y)));
    check(densest > 0 && densest <= 110, "a dead lens's glyph is --cr-dim, its .42 alpha kept (an SVG colour drops it)");
    const QImage hot = stencil::gui::themedIcon(QStringLiteral("folder"), Qt::white, 18).pixmap(QSize(18, 18), 2.0, QIcon::Selected).toImage();
    int warm = 0;
    for (int y = 0; y < hot.height(); ++y)
      for (int x = 0; x < hot.width(); ++x) warm += qAlpha(hot.pixel(x, y)) > 200 && qBlue(hot.pixel(x, y)) + 20 < qRed(hot.pixel(x, y));
    check(warm > 0 && skinLook().hotRowGlyph() == creedTokensNow().goldInk, "a hovered menu row's glyph, still or moving, is the pale gold");
    {
      QMenu menu;
      QAction* remove = menu.addAction(stencil::gui::themedIcon(QStringLiteral("trash"), Qt::white, 16), QStringLiteral("Remove"));
      const QColor ink = skinLook().dangerRowLook().ink;
      const bool glyph = skinLook().dangerRowLook().inkGlyph;
      markDangerRow(menu, remove, QColor("#dc2626"));
      const QImage rest = remove->icon().pixmap(QSize(16, 16), 2.0).toImage();
      int red = 0;
      for (int y = 0; y < rest.height(); ++y)
        for (int x = 0; x < rest.width(); ++x) red += qAlpha(rest.pixel(x, y)) > 200 && qRed(rest.pixel(x, y)) > qBlue(rest.pixel(x, y)) + 40;
      check(ink.isValid() && ink.red() > ink.blue() + 40 && ink.lightness() > 160 && menu.styleSheet().contains("item:default{font-weight:normal;color:" + ink.name())
                && menu.styleSheet().contains("default:selected{color:" + skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark()).name()) && (red > 0) == true && glyph == true,
            "a remove row rests pale red (its line art too); hovered, its words the row's gold");
    }
    const QString overlay = creedOverlay(false, QStringLiteral("blue"));
    check(!overlay.isEmpty() && !overlay.contains(QRegularExpression("%[A-Z0-9_]+%")), "the overlay's every token is filled");
    check(buildCreedStylesheet(false, QStringLiteral("blue")).endsWith(overlay), "…and lies over the app sheet");
    const QColor blue = stencil::gui::accentPrimary(QStringLiteral("blue")), aqua = stencil::gui::accentPrimary(QStringLiteral("aqua"));
    check(isCreedTurned(aqua) && !isCreedTurned(blue), "the Aqua preset alone is turned");
    check(creedTokens(aqua, false, true).sea == creedTokens(blue, false, true).sea && creedTokens(blue, false, false).sea != creedTokens(aqua, false, true).sea,
          "Aqua seas as Blue turned to teal; Blue seas in its own blue (user report)");
    check(skinTraits().isLogoStill && skinTraits().hasIconMotion && !skinTraits().isLensAllowed, "the line-art mimes; the crest glows");
    check(!skinTraits().hasChatTail, "a chat bubble has no tail (windows.css .chat-msg::before, ::after none)");
    QImage sky(200, 120, QImage::Format_ARGB32_Premultiplied);
    {
      QPainter p(&sky);
      paintCreedSky(p, sky.rect(), sky.rect(), creedTokensNow(), 0);
    }
    check(creedSeaCount() == 1 && sky.pixelColor(100, 60).alpha() == 255, "the sky paints whole, its sea kept");
    const auto idle = [](bool hot, qreal dpr) { return skinLook().idleFace(hot, 22, dpr, -1)->glyph; };
    const QImage rest = idle(false, 2.0);
    check(idle(false, 2.0) == rest && idle(true, 2.0) != rest && idle(false, 1.0).size() == QSize(22, 22) && rest.size() == QSize(44, 44),
          "the idle card's kept glyph: the same per state and ratio, another hot or on another screen");
    check(skinLook().idleFace(true, 22, 2.0, 60)->glyph != idle(true, 2.0) && skinLook().idleFace(true, 22, 2.0, 1000)->glyph == idle(true, 2.0),
          "hovered, the card's glyph plays its motion (the ridge drawing on) and lands on its rest");
    {
      QMainWindow shell;
      shell.resize(320, 200);
      shell.show();
      const auto shot = [&] {
        QImage img(shell.size(), QImage::Format_ARGB32_Premultiplied);
        shell.render(&img);
        return img;
      };
      QElapsedTimer beats;
      beats.start();
      while (beats.elapsed() < 150) app.processEvents(QEventLoop::AllEvents, 10);
      const QImage first = shot();
      QThread::msleep(80);   // the clock runs on; no beat comes without the event loop
      check(creedFrames() && creedFrames()->isMoving() && shot() == first,
            "a repaint between two beats shows the beat on screen: the sea's kept frame, not one more for the clock");
    }
    creedSeaKeepsItsBeat(app);
    applyCreedLook(false);
    setSkin(Skin::DEFAULT);
    check(creedSeaCount() == 0, "off, the sea and its sprites are let go");
  }

  std::printf("the row:\n");
  {
    check(resolveShow("aqua", MotionMode::WATER, false, "particles") == "stencilCreed", "aqua, Water, Particles-drawn and light");
    check(resolveShow("aqua", MotionMode::WATER, true, "particles") != "stencilCreed" &&
          resolveShow("aqua", MotionMode::WATER, false, "neon") != "stencilCreed" &&
          resolveShow("blue", MotionMode::WATER, false, "particles") != "stencilCreed", "anything less is not the skin");
    check(showByName("stencilCreed") && showByName("stencilCreed")->effect == StageEffect::CREED && isSkinEffect(StageEffect::CREED) &&
          typedWords().contains("stencilcreed") && !showHasCloud("stencilCreed", nullptr), "a typed word that opens no stage");
  }

  return failures ? 1 : 0;
}
