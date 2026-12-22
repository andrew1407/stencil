#pragma once

#include "planExecutor.hpp"

#include <QImage>
#include <QSize>
#include <QString>
#include <functional>
#include <utility>

class QColor;
class QJsonObject;
class QToolButton;

namespace stencil::core { struct UnitFormat; }
namespace stencil::net { class ConnectionManager; }

namespace stencil::gui {

  class CanvasWidget;
  class ChatAppliers;
  class ChatDock;
  class ChatDockHost;
  class ChatSessionController;
  class ConsoleHost;
  class DataExportController;
  class EditorView;
  class MainWindow;
  class Notifications;
  class PopoverController;
  class ProjectHost;
  class ProjectNameBar;
  class ProjectTitleController;
  class SourceOpener;
  class StyleControls;
  class UnitsController;
  struct Project;
  struct RemoteState;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;

  // Live-editor PlanTarget: every op goes through the SAME appliers the toolbar / dialogs use, persistence and co-edit pushes included.
  class ChatPlanTarget : public llm::PlanTarget {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ProjectNameBar* nameBar = nullptr;
      ProjectHost* projectHost = nullptr;
      RemoteState* remote = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      UnitsController* units = nullptr;
      ChatAppliers* chatAppliers = nullptr;
      ChatDockHost* chatDockHost = nullptr;
      ConsoleHost* console = nullptr;
      PopoverController* popover = nullptr;
      SourceOpener* sourceOpener = nullptr;
      StyleControls* styleControls = nullptr;
      EditorView* view = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<ChatDock*()> chatDock;
      std::function<Notifications*()> notify;
      std::function<ChatSessionController*()> chatSession;
      std::function<DataExportController*()> dataExport;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<void(const Settings&, bool persist)> applySettings;
      std::function<void(const QColor& color, bool asUndoStep)> applyTintColor;
      std::function<net::ConnectionManager*()> ensureConnections;
      std::function<void()> fitToWindow;
      std::function<void(const QImage&, const QJsonObject& layout, const QByteArray& bytes, const QString& ext)>
          loadImageWithLayout;
      std::function<void()> onSelectionChanged;
      std::function<QString()> pageSizeValue;
      std::function<void()> persistSettings;
      std::function<void()> refreshActions;
      std::function<void(double scale, bool syncCombo, bool reveal)> setZoom;
      std::function<core::UnitFormat()> unitFormat;
      std::function<void(QToolButton*, const QColor&)> updateColorSwatch;
      std::function<void()> updateImageSizeInfo;
      std::function<QString(bool say)> viewerRefusal;
    };
    // The window's own seam (MainWindow::planTargetSeam).
    explicit ChatPlanTarget(MainWindow& w);
    ChatPlanTarget(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}
    bool hasImage() const override;
    QString editRefusal() const override;
    bool isVideoInput() const override;
    QSize effectiveOriginalSize() const override;
    QSize workingSize() const override;
    core::PageSize pageCm() const override;
    bool applyCropRect(const core::CropRect& rect) override;
    void rotateQuarter(bool clockwise) override;
    double tiltImage(double degrees, double px, double py) override;
    void setImageTurn(const core::Turn& turn) override;
    void setImageFilter(const QString& mode, const QString& tintHex) override;
    void setLayoutLines(const core::Lines& lines) override;
    void commitLayoutLines(const core::Lines& lines) override;
    std::optional<core::EditorMemento> captureEdit() const override;
    core::FormulaContext formulaContext() const override;
    void setFormula(QChar axis, const QString& expr) override;
    void setFormulasEnabled(bool on) override;
    void setPageFormat(const QString& isoName) override;
    void setPageFit(const QString& fit, const QString& anchor) override;
    void setPageCustom(double widthCm, double heightCm) override;
    bool newBlank(const QString& color, const QString& isoName, double widthCm,
                  double heightCm, QString* err) override;
    int stepHistory(bool redo, int steps) override;

    // §10 editor-settings ops: the SAME code paths the settings UI drives
    void setTheme(const QString& mode) override;
    void setAccent(const QString& hex) override;
    void setAccentPreset(const QString& preset, QString* note) override;
    void setDefaultLineStyle(const llm::Action& a) override;
    void setUnits(const QString& value) override;
    void setViewVisibility(int points, int lines) override;
    void clearImage() override;
    bool disconnectServer(const QString& server, QString* err) override;
    // The ops that wait on I/O answer as continuations (PlanAwait), never from a nested loop.
    void connectServerThen(const QString& server, llm::OpDone done) override;
    void extractFramesThen(const QVector<int>& indices, llm::OpDone done) override;
    void openUrlThen(const QString& url, bool incognito, llm::OpDone done) override;
    void setStrictSources(bool on) override;
    void openFileThen(const QString& path, llm::OpDone done) override;
    void openSourceFrameThen(const QString& spec, int frame, llm::OpDone done) override;
    bool copyImage(QString*) override;
    bool copyLayout(QString*) override;
    bool hasDrawnLines() const override;
    bool setCompare(const QString& mode, double split, QString*) override;
    bool setZoom(int percent, bool fit, QString*) override;
    bool removeProjectNamed(const QString& name, bool current, QString* note) override;
    bool renameActiveProject(const QString& name, QString* note) override;
    bool setProjectColor(const QString& color, QString* note) override;
    bool setBlankColor(const QString& color, QString* note) override;
    void openProjectNamedThen(const QString& name, bool last, llm::OpDone done) override;
    void copyActiveProjectThen(const llm::Action& a, llm::OpDone done) override;   // ChatPlanTargetCopy.cpp
    bool setIncognito(bool on, QString* note) override;
    bool setChatPlacement(int open, const QString& dock, QString* note) override;
    bool openDialog(const QString& name, QString* note) override;
    bool clearProjects(bool keepCurrent, QString* note) override;
    bool clearChat(QString*) override;
    // §2.1 multi-image ops
    bool loadAttachment(int index, QString* err) override;
    bool saveProject(const QString& name, const QString& dest, QString* err) override;
    void saveProjectThen(const QString& name, const QString& dest, llm::OpDone done) override;

    QString userTypedText() const override;
    QImage renderResult() const override;

   private:
    const Project* resolveLocalProject(const QString& name, QString* note) const;

    MainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
