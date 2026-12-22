#pragma once
#include "accentDefaults.hpp"
#include "defaultVisuals.hpp"
#include "canvasCore.hpp"
#include "markHits.hpp"
#include "premulImage.hpp"

#include <QColor>
#include <QImage>
#include <memory>
#include <optional>

class QPainter;
class QPolygonF;

// The picture and its layout without a widget: the original, the crop and turn, the lines and
// their undo steps, the look, the filter and compare state, and the paint path that renders them —
// browser twin renderer.js. CanvasWidget is this plus the pointer, the view and the motion; an
// offscreen render (a thumbnail, a plan's sandbox) uses it alone.
namespace stencil::gui {

  struct LiveMarks;
  struct Palette;

  class CanvasScene {
   public:
    enum class CompareMode { NONE, ORIGINAL, VERTICAL, HORIZONTAL };

    CanvasScene();
    virtual ~CanvasScene();

    const QString& getImagePath() const { return imagePath; }
    void setImagePath(const QString& path) { imagePath = path; }
    bool hasImage() const { return !image.isNull(); }
    int imageWidth() const { return image.width(); }
    int imageHeight() const { return image.height(); }

    const QImage& getOriginalImage() const { return originalImage; }   // untouched; image is the cropped region
    // The original with the mirror and rotation baked in — the pixel space cropRect lives in.
    QImage effectiveOriginalImage() const;
    core::CropRect getCropRect() const { return cropRect; }
    // The shown picture is tilt(crop(quarters(mirror(original)))): quarter turns 0..3 clockwise, the
    // mirror left-right, the image turn last at the crop's size (what it uncovers transparent).
    int getRotationQuarters() const { return rotationQuarters; }
    bool getMirrored() const { return mirrored; }
    const core::Turn& getImageTurn() const { return turn; }
    // Natural page size in cm (NOT orientation-swapped) and the page fit: the two shape the default crop.
    void setPageCm(double widthCm, double heightCm);
    void setPageFit(const QString& fit) { pageFit = fit; }
    // Bumped by each picture replacement and off-thread decode start: a decode landing under an older one lost.
    quint64 pictureGeneration() const { return pictureGen; }
    quint64 beginPictureLoad() { return ++pictureGen; }

    // Committed lines only; allLines() also includes the in-progress line (for save).
    const core::Lines& getLines() const { return lines; }
    const core::Line& getCurrentLine() const { return currentLine; }
    core::Lines allLines() const;
    bool canUndo() const { return history.canUndo(); }
    bool canRedo() const { return history.canRedo(); }
    // The step on screen and the steps kept: -1 and 0 on the pristine picture.
    int historyStep() const { return history.step(); }
    int historySize() const { return int(history.size()); }
    // The step on screen: the lines, the crop and turn they sit on, and the filter over them.
    core::EditorMemento memento() const;

    // The document's own edits (CanvasWidget's add the view and the signals). The quarter turns apply
    // before the crop (rotated-original space), the turn after; a zero-width crop default-crops.
    void loadFromImage(const QImage& img, const core::CropRect& cropRect, int rotationQuarters,
                       bool mirrored = false, const core::Turn& turn = {});
    // Pixels are adopted only under a path and never decoded here: `decoded` is read off the GUI thread.
    void restore(const QString& path, const core::Lines& lines, const core::CropRect& cropRect,
                 int rotationQuarters, const QImage& decoded, bool mirrored = false, const core::Turn& turn = {});
    void rotateImage(bool clockwise);
    // A left-right flip of the shown picture; the crop window and the lines follow — one undo step.
    void flipImage();
    // `degrees` clockwise about `at` (shown px; the centre when absent), the lines along, stopped where one
    // would leave the picture; the degrees applied. `step` false leaves the undo step to the caller.
    double tiltImage(double degrees, std::optional<core::Point> at = std::nullopt, bool step = true);
    void applyCrop(const core::CropRect& rect, bool recalc);   // recalc: lines cleared on an orientation flip, else rescaled
    void setLines(const core::Lines& lines);     // replace all, reset the history
    void commitLines(const core::Lines& lines);  // replace all, push ONE undo step
    // Lines, crop and turns as ONE undo step, rebuilt from the original as a restored step's is; true when
    // the view moved. `mirrored` -1 and a null `turn` keep the ones on screen.
    bool commitLayout(const core::Lines& lines, const core::CropRect& crop, int quarters, int mirrored = -1,
                      const core::Turn* turn = nullptr);
    bool undo();
    bool redo();

    // `pointColor` empty = follow `color`.
    void setDefaults(const QString& color, double thickness, double pointSize,
                     const QString& style, const QString& pointColor = QString());
    void setShowPoints(bool on);
    void setShowLines(bool on);
    // What the paint path draws, so all a pointer may hit (model/markHits.hpp).
    model::ShownMarks shownMarks() const { return {showPoints, showLines}; }
    void setDark(bool dark);
    void setAccent(const QString& accentKey);
    void setHighlightColors(const QColor& selGlow, const QColor& hoverRing,
                            const QColor& focusRing);

    // image filters (port of browser/js/core/draw/renderer.js)
    void setImageFilter(const QString& mode, const QColor& tint);
    // A committed pick: ONE undo step when mode or tint differ from the step on screen's; none without a picture.
    bool commitFilter(const QString& mode, const QColor& tint);
    const QString& getImageFilter() const { return imageFilter; }
    const QColor& getFilterColor() const { return filterColor; }

    // Compare view (browser DrawingApp.compareMode): none | original | vertical | horizontal. Transient.
    void setCompareMode(const QString& mode);
    QString getCompareMode() const;
    bool isSplitCompare() const { return compareMode == CompareMode::VERTICAL || compareMode == CompareMode::HORIZONTAL; }
    void setCompareSplit(double fraction);      // divider position 0..1
    double getCompareSplit() const { return compareSplit; }
    void setCompareHoldOriginal(bool on);
    bool getCompareHoldOriginal() const { return compareHoldOriginal; }
    // A blank page's colour IS the page, so compare keeps the tint on the "original" side.
    void setBlankPage(bool on);
    // A compare view, or a viewer guest's host project (pair §6b), is read-only: no highlights or edit gestures.
    bool compareReadOnly() const { return viewOnly || effectiveCompareMode() != CompareMode::NONE; }
    void setViewOnly(bool on) { viewOnly = on; }
    bool isViewOnly() const { return viewOnly; }
    // True where the EDITED image shows — the only place the layout is drawn; gates the hover tip.
    bool compareShowsEdited(double imageX, double imageY) const;
    // The logo drag's clean view: the live paint shows the bare picture; renderToImage and renderCopy never read it.
    void setCleanPreview(bool on);
    bool getCleanPreview() const { return cleanPreview; }

    // Export variants (browser export/service.js): "current" filter + lines, "original" crop and
    // rotation only, "tint" filter only, "split" the composite (`withDivider` bakes the bar in).
    QImage renderToImage(const QString& variant, bool withDivider = false) const;
    QImage renderToImage(bool withOverlay) const;
    // What renderToImage reads (the palette resolved here), copied to render on another thread; QImages share pixels.
    std::shared_ptr<CanvasScene> renderCopy() const;
    // A drag's preview (CanvasWidget::previewEdit): a render copy at the step one undo (`step` -1) or redo (+1)
    // would show, null without one; paintPreview draws a copy at `scale`, its picture, filter and lines, no rings.
    std::shared_ptr<CanvasScene> previewCopy(int step = 0) const;
    void paintPreview(QPainter& p, double scale) const;
    const QImage& getImage() const { return image; }
    QString imageBaseName() const;
    QString imageExt() const;

   protected:
    virtual void sceneChanged() {}   // something the view shows changed; a widget repaints

    // Under `fit` (empty: pageFit): crop → the page's aspect centred on the rotated original, else all of it.
    core::CropRect defaultCropRect(const QString& fit = {}) const;
    bool reframe(const QString& fromFit);   // a crop at fromFit's default takes pageFit's; lines stay on the picture
    void rebuildCroppedFromOriginal(bool turnOnly = false);   // image <- rotated original ∩ cropRect, turned
    void rebuildFilteredImage();
    // The filter's pixels for a picture; GUI-free, so a pool thread may run it.
    static QImage filteredPixels(const QImage& image, core::FilterMode filterMode, const QColor& filterColor);
    void applyDefaultsToCurrent();
    // Every undo step is taken here, so a filter pick is measured against the step on screen.
    void pushStep();
    void resetSteps();
    // True when the step's view differed from the one on screen and was rebuilt; by value, its lines are moved in.
    bool restoreMemento(core::EditorMemento m);

    // Scale 1.0 for renderToImage, scale live; `highlight` rings need `live`, the live view's marks, never in exports.
    void drawLineScaled(QPainter& p, const core::Line& line, int lineIdx, double scale,
                        bool highlight, const LiveMarks* live) const;
    // Compare split (renderer.js drawCompareSplit); the divider hit-test stays in widget space.
    void paintCompareSplit(QPainter& p, CompareMode mode, double scale, bool withDivider = true) const;
    // The "original" side: raw pixels, but a BLANK page as currently coloured. Caller rebuilds the filter cache.
    const QImage& compareBaseImage() const;
    CompareMode effectiveCompareMode() const { return compareHoldOriginal ? CompareMode::ORIGINAL : compareMode; }

    QImage image, originalImage, untilted;   // the shown crop, the untouched original, the crop before the turn
    core::CropRect cropRect;       // width 0 = no crop yet
    int rotationQuarters = 0;
    bool mirrored = false;
    core::Turn turn;               // the image turn, applied after the crop
    double pageWidthCm = 29.7, pageHeightCm = 42.0;
    QString pageFit = QStringLiteral("crop");   // constants.json PAGE_FIT key the default crop frames for
    QString imagePath;
    core::Lines lines;
    core::Line currentLine;
    core::EditorHistory history;

    bool showPoints = true, showLines = true, dark = false;
    QString accentKey = DEFAULT_ACCENT_KEY;  // brand accent for the rubber-band previews
    // DEFAULT_VISUALS' own values until setHighlightColors / setDefaults are called.
    QColor selGlow{defaultVisuals::table().selGlow};
    QColor hoverRing{defaultVisuals::table().hoverRing}, focusRing{defaultVisuals::table().focusRing};
    QString defColor = defaultVisuals::table().color;
    QString defPointColor = "";   // empty = points follow defColor
    double defThickness = defaultVisuals::table().thickness;
    double defPointSize = defaultVisuals::table().pointSize;
    QString defStyle = defaultVisuals::table().style;

    // filteredImage is rebuilt lazily on paint when filterDirty is set.
    QString imageFilter = "none";
    core::FilterMode filterMode = core::FilterMode::NONE;   // imageFilter, parsed once when it is set
    QColor filterColor{DEFAULT_ACCENT_HEX};
    QString stepFilter = "none";   // the filter and tint of the undo step on screen
    QColor stepTint{DEFAULT_ACCENT_HEX};
    QImage filteredImage;
    bool filterDirty = true;
    bool filterJobRunning = false;   // a large picture's rebuild on the pool (CanvasFilter.cpp)
    mutable PremulImage shownPremul, basePremul;   // what paintEvent blits, per source picture

    CompareMode compareMode = CompareMode::NONE;
    double compareSplit = 0.5;           // divider position (0..1) for the split modes
    bool compareHoldOriginal = false;    // Alt+Shift+O momentary "peek original"
    bool blankPage = false, viewOnly = false;   // a generated solid-fill page; a viewer's host project (both owner-set)
    bool cleanPreview = false;
    quint64 pictureGen = 0;
    // A render copy's palette (paintPalette's cache belongs to the GUI thread); framePalette: one paint's, read once.
    std::shared_ptr<const Palette> pinnedPalette;
    const Palette* framePalette = nullptr;

   private:
    // The points as DRAWN this frame (a vertex may be in flight); fills the caller's buffer.
    void flownPolygon(const core::Line& line, int lineIdx, double scale, const LiveMarks* live,
                      QPolygonF& poly) const;
    double pointScaleAt(int lineIdx, const core::Line& line, int ptIdx, const LiveMarks* live) const;
    void drawStrokeWake(QPainter& p, const core::Line& line, const QPolygonF& poly, int lineIdx,
                        const QColor& stroke, const LiveMarks& live) const;
    void drawStrokeSpark(QPainter& p, const core::Line& line, const QPolygonF& poly, int lineIdx,
                         const QColor& pointFill, const LiveMarks& live) const;
    void drawFill(QPainter& p, const core::Line& line, const QPolygonF& poly) const;
    void drawGlow(QPainter& p, const core::Line& line, const QPolygonF& poly, int lineIdx,
                  bool highlight, const Palette& pal, const LiveMarks* live) const;
    void drawStroke(QPainter& p, const core::Line& line, const QPolygonF& poly,
                    const QColor& stroke) const;
    void drawPoints(QPainter& p, const core::Line& line, const QPolygonF& poly, int lineIdx,
                    bool highlight, const QColor& stroke, const Palette& pal, const LiveMarks* live) const;
  };

}  // namespace stencil::gui
