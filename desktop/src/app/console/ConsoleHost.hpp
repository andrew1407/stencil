#pragma once
// The window's console part: the console window and the CLI stage, the way they clear, the
// gate CLI mode holds over the window-opening ops, and the flows the command handlers call.
// Browser twin: js/console/shell/gate.js and the facade calls the handlers make.
#include "consoleReply.hpp"
#include <QColor>
#include <QPointF>
#include <QSizeF>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>
#include <optional>

class QAction;
class QDialog;
class QTimer;
class QWidget;

namespace stencil::net { class ConnectionManager; }

namespace stencil::gui {

  class CanvasWidget;
  class ChatPlanTarget;
  class ChatSessionController;
  class CliStage;
  class ConsoleWindow;
  class DataExportController;
  class Notifications;
  class PairController;
  class PopoverController;
  class ProjectHost;
  struct LaunchOptions;
  struct RemoteState;
  struct Settings;
  struct WindowActions;

  class ConsoleHost {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the console window's and the stage's parent
      Settings* settings = nullptr;
      WindowActions* acts = nullptr;
      ProjectHost* projects = nullptr;
      RemoteState* remote = nullptr;
      PopoverController* popover = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<ChatSessionController*()> chat;
      std::function<DataExportController*()> dataExport;
      std::function<PairController*()> pairing;   // names a paired host where a row would print its address
      std::function<std::shared_ptr<ChatPlanTarget>()> planTarget;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<bool()> paintingDark;
      std::function<void()> cycleAccent;
      std::function<void(const QString& key)> previewAccent;
      std::function<void()> endAccentPreview;
      std::function<bool()> fullscreen;
      std::function<void()> leaveFullscreen;
      std::function<void(const Settings&, bool persist)> applySettings;
      std::function<void(const LaunchOptions&)> applyLaunchOptions;
      std::function<QString()> viewerRefusal;
      std::function<QString()> pageSizeValue;
      std::function<QSizeF()> pageCm;   // the page format's width and height, cm
      std::function<void(const QString& fit, const QString& anchor)> applyPageFit;
      std::function<void(bool startBlank)> openImageDialog;
      std::function<bool()> confirmBlankOverServer;
      std::function<void(const QColor&, int width, int height)> createBlankImage;
      // The plan gate a script run holds (ScriptHost::holdPlanGate); null while a plan or script runs.
      std::function<std::shared_ptr<void>()> holdPlanGate;
      std::function<net::ConnectionManager*()> ensureConnections;
      std::function<void()> warnInsecureConnections;
      std::function<void(bool on)> coverChrome;   // the header mark and the dock edges stand down under the stage
    };
    explicit ConsoleHost(Hooks hooks) : hooks(std::move(hooks)) {}

    // The console window: one per window; the trigger toggles it, and an armed popover gesture
    // (PopoverController::armAnchor) opens it as the icon's compact popover instead.
    void openConsole();
    void closeConsole();
    bool consoleOpen() const;
    ConsoleWindow* consoleWindow() const;
    // What a logo show asks: the modal or popover closed, the menu gone, fullscreen left.
    void clearWay();
    // What CLI mode asks: clearWay, every side window, the chat, the console and the stage.
    void closeEverything();

    // CLI mode: the stage over the whole window, entered once it is bare.
    void enterCli();
    void leaveCli();
    bool cliModeOn() const;
    CliStage* cliStage() const;
    // The refusal while CLI mode is on, for an op that would open a window or move the chat.
    std::optional<QString> cliGate(const QString& what) const;
    // The stage repaints with the theme and keeps its status line with the canvas.
    void onThemeApplied();
    void onCanvasChanged();

    // The flows: the status line, the edits and the settings words.
    struct Status {
      QString text;
      QString name;    // the image's, painted in `color`
      QColor color;
      bool hasImage = false;
    };
    Status status() const;
    bool hasImage() const;
    QString editRefusal() const;   // why the editor takes no edit now ('' = it does): a viewer guest's host project
    double speed() const;
    void runScript(const QString& text, support::ConsoleDone done);
    void rotate(int quarters);
    double tilt(double degrees, std::optional<QPointF> at);   // about picture px `at`, the centre when absent; the degrees applied
    // Line `n` alone (1 the first, -1 the last) about picture px `at`, its centre when absent; the degrees
    // applied, or nothing for a line that is not there.
    std::optional<double> rotateLine(int n, double degrees, std::optional<QPointF> at);
    int lineCount() const;
    void flip();
    bool step(bool redo);
    int undoAll();
    QString blank(const QStringList& words);                       // "" = done, else the error
    QStringList format(const QStringList& words, QString* err);
    QStringList fit(const QStringList& words, QString* err);       // `[fit [anchor]]`, PAGE_FIT keys
    QString filterLabel() const;
    QString lineColor() const;
    QString setLineColor(const QString& color);
    QString pointColor() const;
    QString setPointColor(const QString& color);
    QString projectColor() const;
    QString setProjectColor(const QString& color);
    void applyLayoutJson(const QString& json, support::ConsoleDone done);
    // `/apply <path|url>`: the user's file, or a URL they typed (the loose guard), then as above.
    void applyLayoutFrom(const QString& ref, support::ConsoleDone done);
    void save(const QString& path, support::ConsoleDone done);
    void saveLayout();
    QStringList theme(const QString& arg, QString* err);
    QStringList revealSpeed(const QString& arg, QString* err);
    QStringList llm(const QString& key, const QString& value, QString* err);
    QString prompt(const QString& text);
    bool syncToServer() const;
    void setSyncToServer(bool on);

    // The openings: pictures, projects, servers and the browser hand-off.
    void upload(const QString& ref, support::ConsoleDone done);
    void open(const QString& ref, support::ConsoleDone done);
    QString openInNewWindow(const QString& ref);
    QStringList localProjectsRows(bool longForm) const;
    QVector<QStringList> localProjectCells(bool longForm) const;
    void projectsThen(const QString& serverUrl, bool longForm, std::function<void(QStringList)> done);
    QStringList connectionsRows() const;
    void connectThen(const QString& url, const QString& token, std::function<void(QString err)> done);
    QString disconnect(const QString& url);
    void fetchThen(const QString& name, const QString& serverUrl, support::ConsoleDone done);
    void browser(bool incognito, support::ConsoleDone done);

   private:
    // A launch link at /open: true when `ref` was one (opened, or refused for naming nothing this app opens).
    bool openLaunchLink(const QString& ref, const support::ConsoleDone& done);
    void buildWindow();
    void openConsolePopover();
    void buildStage();
    void coverChrome(bool on);
    void rebuildWindowForSkin();   // the shell is built per skin: a switch rebuilds it with its scrollback kept   // the dock edges and the header mark stand down under the stage, as under a show
    bool windowBare() const;
    QString localProjectId(const QString& ref) const;

    Hooks hooks;
    QPointer<ConsoleWindow> window;
    QPointer<CliStage> stage;
    QTimer* wayPoll = nullptr;
    int wayTries = 0;
  };

}  // namespace stencil::gui
