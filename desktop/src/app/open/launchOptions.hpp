#pragma once
#include <QString>
#include <QStringList>
#include <vector>

#include "launchUri.hpp"

class QCoreApplication;
class QUrl;

// Command-line launch options — the desktop twin of the browser's URL deep-links (applyExternalLaunch / applyProjectDeepLink).
// Applied after the window is shown so async network / video resolution runs on the event loop.
namespace stencil::gui {

  struct LaunchOptions {
    // --theme dark|light (a launch URI may also say system); hasTheme gates it so an absent flag leaves the persisted preference untouched.
    bool hasTheme = false;
    QString theme;  // "dark" | "light" | "system"

    // Servers a launch URI connects before anything opens, each with the token paired to it
    // ("" = the saved one, else a minted session).
    std::vector<launchUri::Connect> connect;

    // --project <name> (case-insensitive); wins over --src.
    QString project;

    // A launch URI's `project=<url>.stencil`: fetched strict, then opened as a project file.
    QString projectFileUrl;

    // --src <path|url>: local path, remote image URL, or a video frame.
    QString src;

    // Ranked alternatives for --src, tried in order when it fails; NOT parsed from argv — a
    // dragged link and the <img> it wrapped are both candidates for the same picture.
    QStringList srcFallbacks;

    // --frame <n>: 0-based; negative/invalid clamps to 0.
    int frame = 0;

    // --incognito is ignored for --project, as in the browser (it rides the external-image launch, not a project link).
    bool incognito = false;

    // --layout <path|url>: applied once a --src image has loaded.
    QString layout;

    bool projects = false;

    // NOT parsed from argv — set by the Open-Image dialog's "Open in new window" handoff. Mirrors the LinksDialog model.
    bool hasCropOverride = false;
    bool cropToPage = false;
    bool cropLandscape = false;
    QString cropPage;
    // The rect the crop stage was left on, in original-image pixels; width 0 ⇒ nothing was
    // dragged and the page crop centres. Plain doubles: this header stays off the core seam.
    double cropX = 0, cropY = 0, cropW = 0, cropH = 0;

    // Set per field a launch URI supplied (or, for the source, a web drop handed to a new window): a
    // page's choice, so fetched strict (no loopback), unlike a --src or --layout the user typed.
    bool srcFromLink = false;
    bool layoutFromLink = false;

    // A bare positional file (OS "Open With"); routed through the drag-and-drop open path. Lower priority than --src.
    QString file;

    // stencil:// deep-link fields (parseStencilUrl). A saved token is reused, else minted via POST /auth/token — no token rides the link.
    QString serverUrl;
    QString serverProjectId;
    qint64 serverVersion = 0;   // `version=`: the project version the link was made at; 0 = none
    // Inline layout JSON (`layout=`), the in-URL variant of --layout.
    QString layoutJson;

    // A .stc riding the link (`script=`, 1..LAUNCH.scriptMaxChars), opened in the Script window
    // whatever `scriptMode` it names; scriptDropped = one arrived over the cap.
    QString script;
    bool scriptDropped = false;

    // A plain launch: applyLaunchOptions does nothing and the session restore stands.
    bool empty() const {
      return !hasTheme && project.isEmpty() && projectFileUrl.isEmpty() && src.isEmpty() && layout.isEmpty() &&
             !projects && !incognito && file.isEmpty() && serverUrl.isEmpty() &&
             serverProjectId.isEmpty() && layoutJson.isEmpty() && script.isEmpty() && !scriptDropped &&
             connect.empty();
    }
  };

  // The desktop's subset of a launch URI (launchUri.hpp) onto the options: the server reference or
  // project locator, the source and frame, the layout, incognito, the script, the theme and the
  // connections. A blank, the name, the editor settings and the assistant keys have no flag here.
  void adoptLaunchUri(LaunchOptions& o, const launchUri::LaunchUri& link);

  // LAUNCH.scriptMaxChars (common/config/constants.json through the qrc): the longest script a link carries.
  int launchScriptMaxChars();

  // QCommandLineParser (exact long-option matching keeps --project / --projects distinct); a stencil:// positional routes through parseStencilUrl.
  LaunchOptions parseLaunchOptions(const QCoreApplication& app);

  // Grammar mirrored by browser/js/core/launch/deepLink.js buildStencilSchemeUrl: server+id win over src; unknown params ignored;
  // src is restricted to web/data sources — links are remotely clickable, so local paths never ride them.
  // A script (`script=`; a `scriptMode=` beside it is ignored) rides beside either, or alone.
  LaunchOptions parseStencilUrl(const QUrl& url);

  // A stencil:// link given as the positional argument, over the flags already parsed: the link's
  // source, layout, frame and script win, and either side's incognito holds.
  void adoptLinkOptions(LaunchOptions& o, const LaunchOptions& link);

}
