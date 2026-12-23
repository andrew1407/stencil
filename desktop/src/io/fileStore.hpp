#pragma once
#include "accentDefaults.hpp"
#include "defaultVisuals.hpp"
#include "../llm/client/llmSettings.hpp"
#include "cropGeometry.hpp"
#include "turnGeometry.hpp"
#include "models.hpp"
#include "ProjectsStore.hpp"
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <optional>
#include <vector>
// File persistence — browser twin browser/js/core/storage/storage.js + projectsStore.js. All state lives in
// one gitignored directory (desktop/.stencil/); JSON is Qt's here, so core/ stays STL-only.
namespace stencil::gui {

  // Persisted settings + default visuals (browser DEFAULT_VISUALS).
  struct Settings {
    QString themeMode = "system";     // "system" | "light" | "dark"; the legacy `theme` key migrates on load
    // Accent preset key (theme.hpp accentPresets); browser data-accent twin.
    QString accentColor = DEFAULT_ACCENT_KEY;
    bool autosave = true;
    // Off: edits to a fetched server project stay in this session only — never pushed nor autosaved.
    bool syncToServer = true;
    bool showPoints = true;
    bool showLines = true;
    QString defaultColor = defaultVisuals::table().color;
    // Empty = follow defaultColor (core::Line::pointColor), so an old settings file keeps its behaviour.
    QString defaultPointColor = "";
    double defaultThickness = defaultVisuals::table().thickness;
    double defaultPointSize = defaultVisuals::table().pointSize;
    QString defaultStyle = defaultVisuals::table().style;   // solid | dashed | dotted
    QString defaultFillColor = defaultVisuals::table().fillColor;   // a newly LOCKED area's fill
    QString selGlowColor = defaultVisuals::table().selGlow;       // selection glow (lines + points)
    QString hoverRingColor = defaultVisuals::table().hoverRing;   // hover ring around points
    QString focusRingColor = defaultVisuals::table().focusRing;   // focused/clicked point ring
    QString pageSize = "A3";          // a named ISO format ("A3", "B5", …) | custom
    double customPageWidth = 21.0, customPageHeight = 29.7;
    QString pageFit = "crop", pageAnchor = "center";   // constants.json PAGE_FIT keys (model/pageFitCore.hpp)
    // "cm" | "mm" | "in"; lengths are always STORED in cm.
    QString units = "cm";
    bool allowFormulas = false;
    QString formulaX, formulaY;
    bool tooltipEnabled = true;
    bool tooltipShowPage = true, tooltipShowScreen = true, tooltipShowCoords = true;   // browser tooltipShowPage/Screen/Coords
    // "none" | "bw" | "sepia" | "invert" | "contour" | "custom"; filterColor is the custom tint.
    QString imageFilter = "none";
    QString filterColor = DEFAULT_ACCENT_HEX;
    int holdDrawDelay = defaultVisuals::table().holdDrawDelay;   // ms
    // Motion (browser js/ui/motion/motionPrefs.js; support/modal/modalReveal.hpp drives them).
    QString drawingAnimations = "particles";   // particles | neon | transition | none; an old bool: particles / none
    bool multiWindow = false;   // windows side by side, non-modal (browser motionPrefs multiWindow)
    bool hoverPreview = true;   // a rested hover on a selector's row previews it (browser motionPrefs hoverPreview)
    QString toolbarLayout;      // Visuals ▸ Top menu look as compact JSON, "" = the canon (support/toolbarLook/toolbarLayout.hpp)
    bool fsEdgeReveal = true;   // fullscreen: an edge brings in the tool rows, the panel and an unpinned chat (browser fsReveal)
    bool syncVisuals = false;   // every window wears one look (lookFields.hpp), else each its own (browser syncVisuals)
    // "particles" | "water" | "fire" | "slide" | "transition" | "none"; unknown reads as "particles".
    QString motionMode = "particles";
    double motionSpeed = 0.37;   // motion.json speed.default; clamped where applied (support/motionPrefs.hpp)
    double consoleSpeed = 0.27;   // motion.json consoleSpeed.default; the console text speed (support/console/consolePace.hpp)
    QString notifyChannel = "toast";   // "toast" | "system": the in-app stack or the OS notification centre (support/notify)
    QString pairAccess = "view";       // "view" | "edit": what a new pairing guest may do (net/pair/PairConfig.hpp newGuestAccess)
    // Desktop-only "Open in…" targets; the browser keeps its own in browser/js/config/openInConfig.json.
    QString browserBaseUrl = "http://localhost:8080";
    QString telegramBotUsername;
    // AI assistant (llm-contract.md §5): ships OFF until the user picks a provider. An
    // empty llmServerUrl resolves at use time to the first saved connection (net/connectionStore).
    QString llmProvider = "none";       // "none" | "ollama" | "openai-compat" | "anthropic" | "stencil-server"
    QString llmBaseUrl = stencil::llm::defaultLlmBaseUrl(QStringLiteral("none"));
    QString llmModel;
    QString llmApiKey;                  // openai-compat only (Bearer); never the anthropic session key
    QString llmServerUrl;               // stencil-server only ("" = first saved connection)
    // Chat persistence opt-in (llm-contract.md §12): OFF by default; incognito never persists.
    bool saveChatsWithProject = false;
    // false = user right, assistant left (browser chat/layoutPrefs.js CHAT_SIDE_SWAPPED twin).
    bool chatSwapSides = false;
    // Platform menu bar (macOS/Unity global bar); inert on Windows.
    bool nativeMenuBar = true;
    // QMainWindow::saveState() bytes, base64; "" = never saved.
    QString windowState;
  };

  // The autosaved in-progress drawing (browser localStorage layout blob).
  struct Session {
    QString imagePath;
    QString pageSize = "A3";
    double scale = 1.0;
    core::Lines lines;
    double customPageWidth = 21.0, customPageHeight = 29.7;
    QString pageFit = "crop", pageAnchor = "center";
    // drawMode is "line" | "rect" (browser storage.js).
    QString imageFilter = "none";
    QString filterColor = DEFAULT_ACCENT_HEX;
    QString drawMode = "line";
    // Rotated-image pixels; width 0 = no crop stored → default centered crop on load.
    core::CropRect cropRect;
    int rotationQuarters = 0;
    bool mirrored = false;   // the original mirrored left-right before the turn
    core::Turn imageTurn;    // the turn over the cropped picture
    // The project being edited (empty = unsaved), so a relaunch knows WHOSE pixels these are.
    QString activeProjectId;
  };

  // One saved project: registry metadata (core::ProjectsStore) + layout payload.
  struct Project {
    core::ProjectMeta meta;
    QString imagePath;
    QString linkedFile;   // the .stencil it syncs to; the CLI's /desktopsync reads it out of the registry
    core::Lines lines;
    core::CropRect cropRect;
    int rotationQuarters = 0;
    bool mirrored = false;
    core::Turn imageTurn;
    // llm-contract.md §12.1; empty = no saved chat.
    QJsonObject chat;
    // 0 = never saved → MainWindow falls back to fitToWindow() (browser `if (layout.zoom)` gate).
    double zoomScale = 0.0;
    int scrollLeft = 0;
    int scrollTop = 0;
  };

  // The first-run display unit from the system locale (core localeUnit; fileStore.cpp).
  QString localeDefaultUnit();

  namespace fileStore {
    QString stateDir();
    QString settingsPath();
    QString sessionPath();
    QString projectsPath();
    // Owner-only (0600) sidecar for SECRETS (saved connection tokens) — never QSettings plaintext.
    QString secretsPath();
    QJsonObject loadSecrets();
    void saveSecrets(const QJsonObject& o);

    Settings loadSettings();
    void saveSettings(const Settings& s);
    // The skin word on at the last quit as stored ("" = none, support::skinNamed reads it); `scenes` {skin: {id, version}} (skin/scene.js).
    QString loadSkin(QJsonObject* scenes = nullptr);
    void saveSkin(const QString& name, const QJsonObject* scenes = nullptr);

    // Exposed so the round-trip is unit-testable without disk; `base` supplies defaults for absent keys.
    QJsonObject settingsToJson(const Settings& s);
    Settings settingsFromJson(const QJsonObject& o, const Settings& base = Settings());

    std::optional<Session> loadSession();
    void saveSession(const Session& s);
    void clearSession();

    std::vector<Project> loadProjects();   // flushes any pending saveProjects first
    void saveProjects(const std::vector<Project>& projects);   // io/deferredWrite.hpp
    void flushWrites();   // …force those out: on the way out of the app

    // Exposed so the `color` round-trip is unit-testable without disk (browser projectsStore.js twin).
    QJsonObject projectToJson(const Project& pr);
    Project projectFromJson(const QJsonObject& o);

    // Line <-> JSON (browser storage.js line fields); reused by the layout data actions.
    QJsonObject lineToJson(const core::Line& line);
    core::Line lineFromJson(const QJsonObject& o);
    QJsonArray linesToJson(const core::Lines& lines);
    core::Lines linesFromJson(const QJsonArray& arr);

    struct LayoutMeta {
      QString pageSize;             // "" = omit; else a named ISO format | "custom"
      double customPageWidth = 0, customPageHeight = 0;   // cm; 0 = unset
      QString pageFit, pageAnchor;   // "" = omit; else constants.json PAGE_FIT keys (unknown → crop / center)
      bool allowFormulas = false;
      QString formulaX;             // "" = identity transform
      QString formulaY;
    };

    // Browser layout.js buildLayoutPayload twin: cropRect, rotationQuarters, mirrored and imageTurn are omitted
    // when empty/0/false/unturned so old exports stay byte-identical; parseLayoutJson leaves an absent out-pointer untouched.
    QJsonObject buildLayoutJson(int w, int h, const core::Lines& lines,
                                const QString& imageFilter = "none",
                                const QString& filterColor = DEFAULT_ACCENT_HEX,
                                const core::CropRect& cropRect = {}, int rotationQuarters = 0,
                                const LayoutMeta& meta = {}, bool mirrored = false, const core::Turn& turn = {});
    LayoutMeta parseLayoutMeta(const QJsonObject& o);
    core::Lines parseLayoutJson(const QJsonObject& o, int& wOut, int& hOut, core::CropRect* cropOut = nullptr,
                                int* rotOut = nullptr, bool* mirroredOut = nullptr, core::Turn* turnOut = nullptr);

    // .stencil portable project file — browser/js/core/project/file.js twin; QtCore-only (image as base64).
    inline constexpr int STENCIL_FILE_VERSION = 1;
    struct ProjectFileData {
      QString name = "Untitled";
      QString color;              // "#rrggbb" or "" (omitted from the file when empty)
      QString description;        // free-text description or "" (omitted from the file when empty)
      QStringList keywords;
      QString source, resource;
      bool blank = false;
      QString blankColor;
      QByteArray imageBytes;      // ENCODED original image (PNG/JPEG…), NOT base64
      QString imageExt = "png";
      int imageWidth = 0, imageHeight = 0;
      QJsonObject layout;         // the export layout (fileStore::buildLayoutJson)
      bool hasTheme = false;
      QString themeMode;          // "light" | "dark"
      QString themeAccent;        // accent preset key or "#rrggbb"
      // llm-contract.md §12.3; written only when the save-chats toggle is on.
      QJsonObject chat;
    };
    QByteArray buildProjectFile(const ProjectFileData& pf);
    // On success `out.imageBytes` holds the DECODED image.
    bool parseProjectFile(const QByteArray& bytes, ProjectFileData& out, QString* err = nullptr);

    // llm-contract.md §12.1: text-only, most recent 32 turns; unknown roles/fields/versions are dropped.
    inline constexpr int CHAT_DOC_VERSION = 1;
    inline constexpr int CHAT_DOC_MESSAGE_LIMIT = 32;
    QJsonObject buildChatDoc(const QJsonArray& messages, qint64 savedAt);
    QJsonArray parseChatDoc(const QJsonObject& doc);

    QString hotkeysPath();
    // Shortcut overrides over hotkeysConfig.json (browser STORAGE_KEYS.hotkeys twin).
    QHash<QString, QString> loadHotkeys();
    void saveHotkeys(const QHash<QString, QString>& overrides);

    // When this app last opened each local project (epoch ms; absent = never), behind the projects
    // list's "Recently opened" orders. Browser twin: core/project/meta/projectOpened.js.
    inline constexpr int PROJECT_OPENED_CAP = 500;   // the newest kept; an older one reads as never
    QString projectOpenedPath();
    QHash<QString, qint64> loadProjectOpened();
    void markProjectOpened(const QString& id, qint64 now);
  }

}
