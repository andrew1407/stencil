#pragma once
// The editor window's per-widget style sheets: toolbar labels and chips, the project name field,
// the colour swatches, the context menu's toggles and the canvas tooltip. The app-wide sheet is
// resources/qss/app/; these are the pieces one widget wears on its own.
#include <QColor>
#include <QString>

#include "../theme/theme.hpp"   // Palette

namespace stencil::support {

  QString statusHintSheet();
  // `pt` = the 9.5px section caption in points at the label's dpi.
  QString sectionLabelSheet(double pt, int weight = 700);
  QString viceSectionLabelSheet(double pt);
  // Either caption above in a section's own `color` ('' = the theme sheet's): the top menu's and its editor's.
  QString sectionCaptionSheet(double pt, bool heavy, int weight, const QString& color);
  QString logoButtonSheet();
  QString formulaErrorSheet();
  QString compareLabelSheet();
  QString multiSelectLabelSheet();
  QString viewToggleSheet();
  QString imageSizeInfoSheet(const QString& ink);
  QString contextToggleSheet(const QColor& text, const QString& checkPath, const QString& dotPath);
  QString projectNameEditingSheet(const QString& fg, const QColor& accent);
  QString projectNameRestingSheet(const QString& fg, const QColor& accent);
  // `labelled`: a captioned chip keeps 6px side padding; `skin` squares its corners.
  QString colorSwatchSheet(const gui::Palette& pal, bool labelled, bool skin);
  QString colorSwatchSheet(const QString& well, const QString& rim, const QString& hover, const QString& ink, bool labelled,
                           int radius);
  QString faceLeftPadSheet(int px);

}  // namespace stencil::support
