#pragma once
#include "CanvasScene.hpp"
#include "IdleCard.hpp"
#include "gesture.hpp"
#include "holdGlue.hpp"
#include "lineBounds.hpp"
#include "liveMarks.hpp"
#include "pointerTuning.hpp"
#include "strokeGrowth.hpp"
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>
#include <functional>
#include <vector>

// The drawing surface — browser twin renderer.js (what to draw) + zoom/pan.js (scale): the
// CanvasScene plus the pointer, the selection, the view and the motion.
namespace stencil::gui {

  namespace chain = core::chain;
  class CanvasWidget : public QWidget, public CanvasScene {
    Q_OBJECT
   public:
    enum class DrawMode { LINE, RECT };

    explicit CanvasWidget(QWidget* parent = nullptr);

    // `decoded` = the pixels of `path`, read off the GUI thread; false (nothing changes) without them.
    bool loadImage(const QString& path, const QImage& decoded);
    void restore(const QString& path, const core::Lines& lines, double scale, const core::CropRect& cropRect,
                 int rotationQuarters, const QImage& decoded, bool mirrored = false, const core::Turn& turn = {});
    void rotateImage(bool clockwise);
    void flipImage();
    // The scene's, plus the signals; a `burst` (a wheel or key run) commits its one step once it goes quiet.
    double tiltImage(double degrees, std::optional<core::Point> at = std::nullopt, bool burst = false);
    void applyCrop(const core::CropRect& rect, bool recalc);
    void loadFromImage(const QImage& img, bool keepZoom = false);   // keepZoom: no scale reset
    void loadFromImage(const QImage& img, const core::CropRect& cropRect, int quarters, bool mirrored = false, const core::Turn& turn = {});
    void clearImage();
    void setIdleHintHidden(bool on);   // off while the clear's dust falls (.canvas-clearing)
    QRect idleCardGlobalRect() const;  // GLOBAL rect of the card; empty when it is not showing
    bool getIdleHintHidden() const { return idle.hidden; }

    void setScale(double scale);
    double getScale() const { return scale; }
    double hitRadius(double basePx) const { return basePx / (scale > 0 ? scale : 1.0); }   // constant on screen

    void setLines(const core::Lines& lines);     // replace all, reset the history
    void commitLines(const core::Lines& lines, bool restyled = false);  // replace all, ONE undo step; `restyled`: the same lines recoloured, selection kept
    // ONE step; refits.
    bool commitLayout(const core::Lines& lines, const core::CropRect& crop, int quarters, int mirrored = -1, const core::Turn* turn = nullptr);
    bool commitFilter(const QString& mode, const QColor& tint);  // the scene's pick, plus changed()
    void startNewLine();      // commit the in-progress line, begin a fresh one
    void deleteLastPoint();   // remove the last point of the in-progress line
    void clearAll();          // remove every line
    void unchainSelectedLine();
    void undo();
    void redo();

    const core::Line* panelLine() const;   // the selection panel's line; focused point -1 = none
    int panelLineIdx() const;
    void setListHoverPoint(int ptIdx);   // hover arriving FROM the panel lists; -1 clears
    void setListHoverLine(int lineIdx);
    int getSelectedPoint() const { return selectedPoint; }
    void selectPoint(int index);
    void deletePoint(int index);
    // axis 0 = x, 1 = y; image px; no clamping (browser drawingApp.js setPointCoord).
    void setPointCoord(int index, int axis, double value);
    void deselect();
    DrawMode getDrawMode() const { return drawMode; }
    void setDrawMode(DrawMode mode);
    // Returns the chosen index (-1 = none).
    int selectLineAt(double x, double y);
    int getSelectedLineIdx() const { return selectedLineIdx; }
    core::Line* selectedLine();
    const core::Line* selectedLine() const;
    std::vector<int> selectedIndices() const;
    int selectionCount() const { return static_cast<int>(selectedIndices().size()); }
    bool isLineSelected(int i) const;
    void toggleLineSelection(const core::Point& ip);
    void selectLineByIndex(int idx);            // single-select line `idx`
    void toggleLineSelectionByIndex(int idx);   // Ctrl+Shift+click a list row
    void removeLineByIndex(int idx);            // delete line `idx` (list 🗑)
    // `about` (widget px) stops at the image edge, and with no line selected tilts the image (a burst).
    void rotateSelectedLine(double angleRad, std::optional<QPoint> about = std::nullopt);
    void flipSelectedLine(bool horizontal);     // Alt+Shift+↑/↓ mirror about the bbox centre
    void nudgeSelected(double dx, double dy);   // arrow-key translate (image-space px)

    // `preview`: a colour still being picked, its step debounced; `idx` edits that row's line instead.
    void setSelectedLineColor(const QString& color, bool preview = false);
    void setSelectedLineThickness(double thickness, int idx = -1);
    void setSelectedLinePointSize(double pointSize, int idx = -1);
    void setSelectedLinePointColor(const QString& pointColor, bool preview = false, int idx = -1);
    void setSelectedLineStyle(const QString& style);
    void setSelectedLineFill(const QString& fillColor, bool preview = false);
    void setLineName(int idx, const QString& name);   // model::lineNameOf; one step, none if unchanged
    void setLineHidden(int idx, bool hidden);         // a hidden line is kept, neither painted nor hit
    void deleteSelectedLine();
    // The pointer gesture in flight let go unfinished: a drag's lines back where it took them, nothing to commit.
    void cancelGesture();
    bool isZoomBandActive() const { return gesture.is(Gesture::ZOOM_RECT); }
    bool getIsDrawing() const { return isDrawing; }
    void setHoldDrawDelay(int ms);   // the hold-to-draw dwell (browser holdDraw.js)
    int holdDrawDelay() const { return hold.delayMs; }
    // A toolbar drag's preview: `copy` (previewCopy, then edited) is painted in the scene's place; the document,
    // its history, the selection and every signal stay as they are. Null paints the scene again.
    void previewEdit(std::shared_ptr<CanvasScene> copy);
    bool previewingEdit() const { return editPreview != nullptr; }
   signals:
    void hovered(double imageX, double imageY);  // image-space cursor position
    // `immediate`: a modifier change (refreshHoverForModifiers) updates at once; a move waits out the reveal delay.
    void hoverDetail(double imageX, double imageY, const QPoint& globalPos,
                     Qt::KeyboardModifiers mods, bool immediate = false);
    void hoverLeft();  // cursor left the canvas -> hide tooltip
    // The pointer really LEFT the widget (leaveEvent); hoverLeft also fires mid-canvas on drags.
    void canvasLeft();
    // lineIdx -1 with a valid ptIdx = the in-progress line; overLineIdx = committed line under the cursor.
    void canvasHoverChanged(int lineIdx, int ptIdx, int overLineIdx);
    void changed();                              // lines or history changed
    void filterRestored(const QString& mode, const QColor& tint);  // an undo or redo put it back
    void selectionChanged();
    void statusMessage(const QString& text);
    void contextRequested(const QPoint& globalPos);
    void blankImageRequested();
    void drawingModeChanged(bool drawing);
    void drawModeChanged(DrawMode mode);  // line vs. rect
    void panBy(int dx, int dy, bool fast);          // drag pan, widget-space px
    void fitRequested(bool eased = false);          // eased: a double-click, glided as Fit; else lands at once
    void zoomAtCursor(int dir, const QPoint& posInWidget, bool fast);
    void zoomByFactorAt(double factor, const QPoint& posInWidget);   // trackpad pinch, about the cursor
    void zoomToRect(const QRectF& imageRect);       // image-space rect
   public slots:
    void startDrawingMode();
    void stopDrawingMode();
    // The step undo and redo take (and a fit change, re-framing its crop): the scene restored, the view refitted when it changed.
    void takeHistoryStep(const std::optional<core::EditorMemento>& step);
   protected:
    void sceneChanged() override { bounds.clear(); update(); }
    void paintEvent(QPaintEvent* event) override;
    void refreshFilter();   // a picture of FILTER_ASYNC_MIN_PIXELS or more rebuilds on the pool
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    bool event(QEvent* event) override;  // intercepts QEvent::NativeGesture (trackpad pinch)
    void leaveEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // a modifier change re-applies the hover
   private:
    friend class GestureRoutes;   // each gesture's move and release
    void toggleLineIndex(int idx);
    void keepLineSelection();   // after a turn, flip or history step: drop indices past the end
    void mutateSelectedLine(const std::function<void(core::Line&)>& set, bool commit = true, int idx = -1);
    // Widget-space bounds of one line (-1 = in-progress), padded for stroke, rings and flights; paintRect() the
    // same from LineBounds. strokeFxRect(): lines in flight; dragRect(): an Alt-drag's; hoverDirty(): rings.
    QRect lineRect(int lineIdx) const;
    QRect paintRect(int lineIdx) const;
    QRect strokeFxRect() const;
    QRect hoverDirty(int wasHover, int wasOver) const;
    QRect dragRect() const;
    LiveMarks liveMarks() const;
    void flyInPoint(int lineIdx, const core::Line& line, int ptIdx, const QPointF* from = nullptr,
                    double holdMs = 0.0);
    void flyInPoints(int lineIdx, const core::Line& line, int startIdx, int count);
    // A flight is keyed by LINE INDEX: anything that renumbers the lines (undo, restore, removal)
    // must ground them first, or the last one finishes on whatever line inherited its number.
    void resetStrokeFx();
    double fxNow() const;
    void beginAltDrag(const core::Point& ip, Qt::KeyboardModifiers mods, const QPoint& globalPos);
    // Alt+Ctrl: pull a NEW point out of the line under the cursor, breaking a closed area (core lineChain).
    bool beginPullOut(const core::Point& ip);
    void beginZoomRect(const QPoint& widgetPos);
    bool handleCtrlClick(const core::Point& ip);   // true = it consumed the click
    void handleDrawingClick(const core::Point& ip, Qt::KeyboardModifiers mods, const QPoint& widgetPos);
    bool breakChain(core::Point ip, bool repeat);   // ⌘/Ctrl+click or a double-click while drawing
    void beginHold(const QPoint& widgetPos);
    void stopHold();
    void handleHoldTick();
    void holdStart(double widgetX, double widgetY);
    void holdDrop(double widgetX, double widgetY);
    void holdCommit();
    double holdNowMs() const;
    const core::Point* holdAnchor() const;
    bool nearCompareDivider(const QPoint& widgetPos) const;
    core::Point toImageSpace(int widgetX, int widgetY) const;
    void commitHistory();
    core::Line* mutablePanelLine();
    void createRect(double x1, double y1, double x2, double y2);
    void insertPointOnSegment(int lineIdx, int insertIdx, double x, double y);
    void addConnectedPoint(double x, double y);
    void closeContinuedShape();
    bool tryCloseShapeAt(const core::Point& ip);   // THE one close route, click and hold-to-draw (browser tryCloseShapeAt)
    void insertContinuationPoint(const core::Point& ip, bool advance);   // the caller validated continueLineIdx
    double closeGrabSize(const core::Line& line) const;   // core::shouldCloseShape's slack, constant on screen
    bool updateHover(double imageX, double imageY);
    void applyHoverCursor(const core::Point& ip, Qt::KeyboardModifiers mods, QPoint at);   // `at` in widget pixels
    void refreshHoverForModifiers(bool immediate = true);
    void adjustThicknessAtCursor(double imageX, double imageY, int dir);
    void scheduleEditCommit();  // debounced commitHistory for wheel edits
    void flushEditCommit();
    // Pivot: ≥2 selected → combined bbox centre; 1 → focused point, else that line's bbox centre.
    void transformSelection(const std::function<void(std::vector<core::Point>&, double, double)>& op);
    double lineHitRadius() const { return hitRadius(pointerTuning::table().lineRadiusPx); }
    double grabHitRadius() const { return hitRadius(pointerTuning::table().grabRadiusPx); }
    // Cleared after any structural change — a stale index would ring a DIFFERENT point.
    void clearHoverCache();

    double scale = 1.0;
    bool isDrawing = false;  // gates left-click point adds
    DrawMode drawMode = DrawMode::LINE;
    // Canonical selection owner: with 2+ entries in the ascending selectedLines, selectedLineIdx is -1.
    int selectedLineIdx = -1;
    std::vector<int> selectedLines;
    int selectedPoint = -1;
    // Continuation: clicks extend the committed line at continueInsertIdx; -1 = not continuing.
    int continueLineIdx = -1, continueInsertIdx = -1;
    HoverMarks hover;
    CanvasGesture gesture;
    HoldGlue hold;
    IdleCard idle{this};
    QTimer editCommitTimer;   // a wheel burst as one undo step (browser saveHistory, DEBOUNCE.editCommitMs)
    // Every route that adds a point hands it to strokeFx; fxTimer repaints while any is moving.
    stroke::Fx strokeFx;
    mutable LineBounds bounds;
    QTimer fxTimer;
    QElapsedTimer fxClock;
    std::shared_ptr<CanvasScene> editPreview;   // previewEdit's copy, painted while set
  };

}
