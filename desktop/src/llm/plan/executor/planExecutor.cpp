// What every PlanTarget shares (llm-contract §1–2, §10): the formula names, the path echo rule and
// the sandbox's blank page. The run is planExecutorRun.cpp; the op groups planExecutor{Image,Edit,State}.cpp.
#include "planExecutorParts.hpp"
#include "CanvasScene.hpp"
#include "planExecutor.hpp"

#include <QColor>
#include <cstring>

namespace stencil::llm {

  core::FormulaContext PlanTarget::formulaContext() const {
    core::FormulaContext ctx;
    const core::PageSize page = pageCm();
    ctx.pageWidthCm = page.width;
    ctx.pageHeightCm = page.height;
    if (hasImage()) {
      const QSize px = workingSize();
      ctx.imageWidth = px.width();
      ctx.imageHeight = px.height();
    }
    return ctx;
  }

  bool PlanTarget::setBlankColor(const QString&, QString* note) {
    if (note) *note = QStringLiteral("blankColor: not available here");
    return false;
  }

  namespace {
    bool separates(QChar c) {
      const ushort u = c.unicode();
      return u == ' ' || (u >= '\t' && u <= '\r') || u == '<' || u == '>' || u == '"' || u == '\'' || u == '`';
    }
    bool among(const char* set, QChar c) { return c.unicode() > 0 && c.unicode() < 0x80 && std::strchr(set, char(c.unicode())); }

    // `needle` stands in `text` as a whole word (common/fixtures/llm/userEcho): opening brackets may lead it, closing
    // ones and sentence punctuation follow it, a separator or an end bounds both; a `folder` may carry its slash.
    bool wholeWordIn(const QString& text, const QString& needle, bool folder) {
      if (needle.isEmpty()) return false;
      for (qsizetype at = text.indexOf(needle); at >= 0; at = text.indexOf(needle, at + 1)) {
        qsizetype open = at;
        while (open > 0 && among("([{", text.at(open - 1))) --open;
        if (open != 0 && !separates(text.at(open - 1))) continue;
        qsizetype close = at + needle.size();
        if (folder && close < text.size() && text.at(close) == QLatin1Char('/')) ++close;
        while (close < text.size() && among(")]}.,;:!?", text.at(close))) ++close;
        if (close == text.size() || separates(text.at(close))) return true;
      }
      return false;
    }
  }  // namespace

  bool urlEchoedIn(const QString& typed, const QString& url) { return wholeWordIn(typed, url, false); }

  bool pathEchoedIn(const QString& typed, const QString& path) {
    if (wholeWordIn(typed, path, false)) return true;
    if (path.contains(QLatin1String(".."))) return false;
    qsizetype end = path.size();
    for (qsizetype slash = path.lastIndexOf(QLatin1Char('/'), end - 1); slash > 0;
         slash = path.lastIndexOf(QLatin1Char('/'), end - 1)) {
      if (wholeWordIn(typed, path.left(slash), true)) return true;
      end = slash;
    }
    return false;  // a bare "/" grants nothing
  }

  bool CanvasPlanTarget::newBlank(const QString& color, const QString& isoName,
                                  double widthCm, double heightCm, QString* err) {
    core::PageSize page = this->page;
    if (!isoName.isEmpty()) {
      const core::PageSize named = core::namedPageSize(isoName.toStdString());
      if (named.width > 0) page = named;
    }
    // §2: explicit cm dims override the format.
    if (widthCm > 0 && heightCm > 0) page = {widthCm, heightCm};
    const auto rgba = core::parseColor(color.toStdString());
    if (!rgba) {
      if (err) *err = QStringLiteral("blank: unknown colour \"%1\"").arg(color);
      return false;
    }
    const core::SizePx px = core::defaultBlankSizePx(page, 96.0);
    QImage img(px.width, px.height, QImage::Format_RGB32);
    img.fill(QColor(rgba->r, rgba->g, rgba->b));
    this->page = page;
    canvas->setPageCm(this->page.width, this->page.height);
    canvas->loadFromImage(
        img,
        core::CropRect{0, 0, static_cast<double>(px.width), static_cast<double>(px.height)},
        0);
    blank = true;
    return true;
  }

  bool CanvasPlanTarget::setBlankColor(const QString& color, QString* note) {
    if (!blank || !canvas->hasImage()) {
      // §10: valid only on a BLANK project — a note+skip, never a plan error.
      if (note) *note = QStringLiteral("only a blank page's background can be recoloured");
      return true;
    }
    const auto rgba = core::parseColor(color.toStdString());
    if (!rgba) {
      if (note) *note = QStringLiteral("unknown colour \"%1\"").arg(color);
      return true;
    }
    // Recolour in place, KEEPING the drawn lines (the point of the op — a
    // fresh `blank` would destroy them).
    const core::Lines keep = canvas->getLines();
    const QSize sz = canvas->getImage().size();
    QImage img(sz, QImage::Format_RGB32);
    img.fill(QColor(rgba->r, rgba->g, rgba->b));
    canvas->loadFromImage(
        img,
        core::CropRect{0, 0, static_cast<double>(sz.width()),
                       static_cast<double>(sz.height())},
        0);
    if (!keep.empty()) canvas->setLines(keep);
    blank = true;  // loadFromImage doesn't change what this canvas holds
    return true;
  }
}  // namespace stencil::llm

