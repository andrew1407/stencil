#include "fileStore.hpp"
#include "fileStoreIo.hpp"
#include "pageFitCore.hpp"
#include "layoutCanon.hpp"
#include "lineName.hpp"
#include "linesCodec.hpp"
#include "localeUnit.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QLocale>
#include <algorithm>

namespace stencil::gui {

  // US customary → inches, everything else (incl. the UK) → cm; a saved preference wins.
  QString localeDefaultUnit() {
    typedef core::localeUnit::MeasurementSystem MS;
    const auto qsys = QLocale::system().measurementSystem();
    const MS sys = (qsys == QLocale::ImperialUSSystem) ? MS::IMPERIAL_US
                 : (qsys == QLocale::ImperialUKSystem) ? MS::IMPERIAL_UK
                                                       : MS::METRIC;
    return QString::fromStdString(core::localeUnit::defaultUnit(sys));
  }


  QJsonObject fileStore::lineToJson(const core::Line& line) {
    QJsonArray pts;
    for (const auto& p : line.points) {
      QJsonObject o;
      o["x"] = p.x;
      o["y"] = p.y;
      pts.append(o);
    }
    QJsonObject o;
    o["points"] = pts;
    o["color"] = QString::fromStdString(line.color);
    o["thickness"] = line.thickness;
    o["pointSize"] = line.pointSize;
    o["style"] = QString::fromStdString(line.style);
    o["locked"] = line.locked;
    o["fillColor"] = QString::fromStdString(line.fillColor);
    // Written ONLY when set: an absent key is how "inherit" round-trips without changing old files' bytes.
    if (!line.pointColor.empty()) o["pointColor"] = QString::fromStdString(line.pointColor);
    if (!line.name.empty()) o["name"] = QString::fromStdString(line.name);
    if (line.hidden) o["hidden"] = true;
    return o;
  }

  namespace {
    // At most `cap` points: a longer line keeps its first ones (browser layout.js sanitizePoints).
    core::Line cappedLine(const QJsonObject& o, int cap) {
      core::Line line;
      for (const auto& v : o["points"].toArray()) {
        if (static_cast<int>(line.points.size()) >= cap) break;
        const QJsonObject po = v.toObject();
        line.points.push_back({po["x"].toDouble(), po["y"].toDouble()});
      }
      const defaultVisuals::Table& def = defaultVisuals::table();
      line.color = o.value("color").toString(def.color).toStdString();
      // Never negative, no cap (browser limits.js storedSize).
      line.thickness = std::max(0.0, o.value("thickness").toDouble(def.thickness));
      line.pointSize = std::max(0.0, o.value("pointSize").toDouble(def.pointSize));
      line.style = o.value("style").toString(def.style).toStdString();
      line.locked = o.value("locked").toBool(false);
      line.fillColor = o.value("fillColor").toString("transparent").toStdString();
      line.pointColor = o.value("pointColor").toString("").toStdString();
      line.name = model::lineNameOf(o.value("name").toString());
      line.hidden = o.value("hidden").toBool(false);
      return line;
    }
  }  // namespace

  core::Line fileStore::lineFromJson(const QJsonObject& o) {
    return cappedLine(o, core::abi::MAX_LINE_POINTS);
  }

  QJsonArray fileStore::linesToJson(const core::Lines& lines) {
    QJsonArray arr;
    for (const auto& l : lines) arr.append(lineToJson(l));
    return arr;
  }

  // Every stored or received layout is bounded as layout.js sanitizeLines bounds it (the core's
  // caps): the line that spends the last point is cut there, and every line after it dropped.
  core::Lines fileStore::linesFromJson(const QJsonArray& arr) {
    core::Lines lines;
    int budget = core::abi::MAX_LAYOUT_POINTS;
    for (const auto& v : arr) {
      if (static_cast<int>(lines.size()) >= core::abi::MAX_LAYOUT_LINES || budget <= 0) break;
      lines.push_back(cappedLine(v.toObject(), std::min(core::abi::MAX_LINE_POINTS, budget)));
      budget -= static_cast<int>(lines.back().points.size());
    }
    return lines;
  }

  // Crop keys are the browser's {x,y,w,h}, the only spelling read. Filter + tint ride
  // along (browser storage.js #buildLayout) so a reopened project restores the same look.
  QJsonObject fileStore::buildLayoutJson(int w, int h, const core::Lines& lines,
                                         const QString& imageFilter,
                                         const QString& filterColor,
                                         const core::CropRect& cropRect,
                                         int rotationQuarters,
                                         const LayoutMeta& meta, bool mirrored, const core::Turn& turn) {
    QMap<QString, QJsonValue> vals;
    vals["imageWidth"] = w;
    vals["imageHeight"] = h;
    vals["lines"] = linesToJson(lines);
    vals["imageFilter"] = imageFilter;
    vals["filterColor"] = filterColor;
    if (cropRect.width > 0 && cropRect.height > 0) vals["cropRect"] = cropRectToJson(cropRect);
    if (rotationQuarters != 0) vals["rotationQuarters"] = rotationQuarters;
    if (!meta.pageSize.isEmpty()) vals["pageSize"] = meta.pageSize;
    if (meta.customPageWidth != 0) vals["customPageWidth"] = meta.customPageWidth;
    if (meta.customPageHeight != 0) vals["customPageHeight"] = meta.customPageHeight;
    if (!meta.pageFit.isEmpty()) vals["pageFit"] = model::canonicalPageFit(meta.pageFit);
    if (!meta.pageAnchor.isEmpty()) vals["pageAnchor"] = model::canonicalPageAnchor(meta.pageAnchor);
    if (meta.allowFormulas) vals["allowFormulas"] = true;
    if (!meta.formulaX.isEmpty()) vals["formulaX"] = meta.formulaX;
    if (!meta.formulaY.isEmpty()) vals["formulaY"] = meta.formulaY;
    if (mirrored) vals["mirrored"] = true;
    if (core::isTurned(turn)) vals["imageTurn"] = turnToJson(turn);
    return layoutCanon::emitExport(vals);  // the canon's key set, not this function's
  }

  // Reports the stored image size (browser dimension check) and, when requested, crop/rotation/mirror.
  core::Lines fileStore::parseLayoutJson(const QJsonObject& o, int& wOut, int& hOut,
                                         core::CropRect* cropOut, int* rotOut, bool* mirroredOut,
                                         core::Turn* turnOut) {
    wOut = o.value("imageWidth").toInt(0);
    hOut = o.value("imageHeight").toInt(0);
    if (cropOut && o.contains("cropRect")) *cropOut = cropRectFromJson(o.value("cropRect").toObject());
    if (rotOut) *rotOut = o.value("rotationQuarters").toInt(0);
    if (mirroredOut) *mirroredOut = o.value("mirrored").toBool(false);
    if (turnOut) *turnOut = turnFromJson(o.value("imageTurn"));
    return linesFromJson(o.value("lines").toArray());
  }

  fileStore::LayoutMeta fileStore::parseLayoutMeta(const QJsonObject& o) {
    LayoutMeta m;
    m.pageSize = o.value("pageSize").toString();
    m.customPageWidth = o.value("customPageWidth").toDouble(0);
    m.customPageHeight = o.value("customPageHeight").toDouble(0);
    m.pageFit = model::canonicalPageFit(o.value("pageFit").toString());
    m.pageAnchor = model::canonicalPageAnchor(o.value("pageAnchor").toString());
    m.allowFormulas = o.value("allowFormulas").toBool(false);
    m.formulaX = o.value("formulaX").toString();
    m.formulaY = o.value("formulaY").toString();
    return m;
  }

  namespace {
    // mediaTypes.json `projectImage`: `mimeOverrides`, else image/<ext>, for a listed extension.
    QString stencilMimeForExt(const QString& ext) {
      static const QJsonObject media = [] {
        QFile f(QStringLiteral(":/config/mediaTypes.json"));
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
      }();
      const QString e = ext.toLower();
      const QJsonObject project = media.value(QStringLiteral("projectImage")).toObject();
      if (!project.value(QStringLiteral("extensions")).toArray().contains(e))
        return project.value(QStringLiteral("fallback")).toString();
      return media.value(QStringLiteral("mimeOverrides")).toObject().value(e).toString(QStringLiteral("image/") + e);
    }
  }

  QByteArray fileStore::buildProjectFile(const ProjectFileData& pf) {
    QJsonObject root;
    root["format"] = "stencil-project";
    root["version"] = STENCIL_FILE_VERSION;
    root["name"] = pf.name.isEmpty() ? QStringLiteral("Untitled") : pf.name;
    if (!pf.color.isEmpty()) root["color"] = pf.color;
    if (!pf.description.isEmpty()) root["description"] = pf.description;
    if (!pf.keywords.isEmpty()) root["keywords"] = QJsonArray::fromStringList(pf.keywords);
    if (!pf.source.isEmpty()) root["source"] = pf.source;
    if (!pf.resource.isEmpty()) root["resource"] = pf.resource;
    if (pf.blank) {
      root["blank"] = true;
      if (!pf.blankColor.isEmpty()) root["blankColor"] = pf.blankColor;
    }
    QJsonObject img;
    img["dataUrl"] = "data:" + stencilMimeForExt(pf.imageExt) + ";base64,"
                     + QString::fromLatin1(pf.imageBytes.toBase64());
    img["ext"] = pf.imageExt;
    img["w"] = pf.imageWidth;
    img["h"] = pf.imageHeight;
    root["image"] = img;
    root["layout"] = pf.layout;
    if (pf.hasTheme) {
      QJsonObject theme;
      if (!pf.themeMode.isEmpty()) theme["mode"] = pf.themeMode;
      if (!pf.themeAccent.isEmpty()) theme["accent"] = pf.themeAccent;
      if (!theme.isEmpty()) root["theme"] = theme;
    }
    // llm-contract.md §12.3; omitted otherwise so plain files are unchanged.
    if (!pf.chat.isEmpty()) root["chat"] = pf.chat;
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
  }
}


