// The page fit at the seam and its glyphs: model/pageFitCore.hpp's keys against constants.json
// PAGE_FIT and the core's enum order, the stores' fallback to crop / center, and each glyph's rest
// pose, hover frames and the still frame motion-reduced asks for (support/icon/pageFit/).
#include "support/check.hpp"
#include "fileStore.hpp"
#include "pageFitCore.hpp"
#include "pageFitIcons.hpp"

#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

using namespace stencil;

namespace {
  QImage frame(const QString& key, double ms) {
    return support::pageFitIconFrame(key, Qt::black, ms, 16, 4.0).pixmap(QSize(16, 16), 4.0).toImage();
  }
  int inked(const QImage& img) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) n += qAlpha(img.pixel(x, y)) > 0;
    return n;
  }
  QStringList everyKey() { return model::pageFitKeys() + model::pageAnchorKeys(); }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  qunsetenv("STENCIL_NO_ANIM");

  std::printf("constants.json PAGE_FIT:\n");
  QFile f(QStringLiteral(":/config/constants.json"));
  check(f.open(QIODevice::ReadOnly), "the qrc carries constants.json");
  const QJsonObject table = QJsonDocument::fromJson(f.readAll()).object().value("PAGE_FIT").toObject();
  const QStringList modes = table.value("modes").toObject().keys(), anchors = table.value("anchors").toObject().keys();
  check(QSet<QString>(modes.begin(), modes.end()) == QSet<QString>(model::pageFitKeys().begin(), model::pageFitKeys().end()),
        "the fit keys are the table's modes");
  check(QSet<QString>(anchors.begin(), anchors.end()) == QSet<QString>(model::pageAnchorKeys().begin(), model::pageAnchorKeys().end()),
        "the anchor keys are the table's anchors");
  bool ordered = true;
  for (int i = 0; i < model::pageFitKeys().size(); ++i) ordered &= int(model::pageFitOf(model::pageFitKeys()[i])) == i;
  for (int i = 0; i < model::pageAnchorKeys().size(); ++i) ordered &= int(model::pageAnchorOf(model::pageAnchorKeys()[i])) == i;
  check(ordered, "each key sits at its core enum's index");
  check(table.value("default").toString() == "crop" && table.value("defaultAnchor").toString() == "center",
        "the table's defaults are the ones an unknown name reads as");
  check(model::canonicalPageFit("stretch") == "crop" && model::canonicalPageAnchor("") == "center", "unknown → crop / center");
  check(model::canonicalPageFit("placeportrait") == "placePortrait" && model::canonicalPageAnchor("TOPLEFT") == "topLeft"
            && model::pageFitOf("FitLandscape") == core::PageFit::FIT_LANDSCAPE,
        "any case reads as the table's spelling");
  check(model::pageFitLabel("placeLandscape") == "Place landscape" && model::pageAnchorLabel("topCenter") == "Top center",
        "labels come from the table");
  check(model::pageAnchorShare("bottomRight") == qMakePair(1.0, 1.0), "an anchor's share is the table's pair");

  std::printf("stores:\n");
  const gui::Settings bogus = gui::fileStore::settingsFromJson(QJsonObject{{"pageFit", "sideways"}, {"pageAnchor", "up"}});
  check(bogus.pageFit == "crop" && bogus.pageAnchor == "center", "a settings file with unknown values reads crop / center");
  const auto cased = gui::fileStore::parseLayoutMeta(QJsonObject{{"pageFit", "PLACEPORTRAIT"}, {"pageAnchor", "bottomleft"}});
  check(cased.pageFit == "placePortrait" && cased.pageAnchor == "bottomLeft", "a layout's keys read in any case");
  gui::Settings s;
  s.pageFit = "fitLandscape";
  s.pageAnchor = "topRight";
  const gui::Settings back = gui::fileStore::settingsFromJson(gui::fileStore::settingsToJson(s));
  check(back.pageFit == "fitLandscape" && back.pageAnchor == "topRight", "settings round-trip the fit");
  const auto none = gui::fileStore::parseLayoutMeta(QJsonObject{{"pageSize", "A4"}});
  check(none.pageFit == "crop" && none.pageAnchor == "center", "a layout without them is crop / center");
  gui::fileStore::LayoutMeta meta;
  meta.pageFit = "placePortrait";
  meta.pageAnchor = "bottomLeft";
  const auto rt = gui::fileStore::parseLayoutMeta(gui::fileStore::buildLayoutJson(4, 4, {}, "none", "#000000", {}, 0, meta));
  check(rt.pageFit == "placePortrait" && rt.pageAnchor == "bottomLeft", "a layout round-trips them");
  check(!gui::fileStore::buildLayoutJson(4, 4, {}).contains("pageFit"), "a layout given no fit omits it");
  const QStringList order = gui::fileStore::buildLayoutJson(4, 4, {}, "none", "#000000", {}, 0, meta).keys();
  check(order.contains("pageFit") && order.contains("pageAnchor"), "…and one given a fit carries both");

  std::printf("glyphs:\n");
  QSet<QByteArray> rests;
  bool allInk = true, allMove = true, settles = true;
  for (const QString& key : everyKey()) {
    const QImage rest = frame(key, 1e9);
    allInk &= inked(rest) > 40;
    allMove &= frame(key, support::pageFitIconMs(key) * 0.3) != rest;
    settles &= frame(key, support::pageFitIconMs(key)) == rest;
    rests.insert(QByteArray(reinterpret_cast<const char*>(rest.constBits()), int(rest.sizeInBytes())));
  }
  check(allInk, "every glyph inks at rest");
  check(rests.size() == everyKey().size(), "every glyph rests on its own drawing");
  check(allMove, "every glyph moves on hover");
  check(settles, "…and lands on its rest pose at its own length");
  check(inked(frame("crop", support::pageFitIconMs("crop") * 0.4)) < inked(frame("crop", support::pageFitIconMs("crop") * 0.8))
        && inked(frame("crop", support::pageFitIconMs("crop") * 0.8)) < inked(frame("crop", 1e9)),
        "the dashed crop square draws itself from start to end");
  check(inked(frame("fitPortrait", 0)) < inked(frame("fitPortrait", 1e9)), "the fit arrows grow out of the centre");
  check(support::pageFitGlyphs().hoverMs >= int(support::pageFitIconMs("crop")), "a hovered row repaints for the longest glyph");
  qputenv("STENCIL_NO_ANIM", "1");
  check(frame("placePortrait", support::pageFitIconMs("placePortrait") * 0.3) == frame("placePortrait", 1e9),
        "motion reduced paints the rest pose");
  qunsetenv("STENCIL_NO_ANIM");

  std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
  return failures ? 1 : 0;
}
