// Empty shells: the live tool rows and points list move into them for the mode (hosted.js).
export const fullscreenLayerInner = () => `
    <!-- Fullscreen hover trigger zones -->
    <div id="fs-top-trigger"></div>
    <div id="fs-right-trigger"></div>
    <div id="fs-left-trigger"></div>
    <div id="fs-bottom-trigger"></div>

    <!-- Fullscreen slide-in: controls (top) -->
    <!-- No Exit button of its own: the revealed strip IS the toolbar, and the fullscreen
         toggle inside it (lit while on) is what leaves — plus Escape. A second control for
         the same thing sat over the rows and read as part of them (user decision). -->
    <div id="fs-controls-panel">
        <!-- The live tool rows stand here while the mode is on -->
    </div>

    <!-- Fullscreen selection panel overlay (shown over canvas when a line is selected) -->
    <div id="fs-selection-panel" style="display:none;position:fixed;z-index:10001;left:0;right:0;pointer-events:auto;"></div>

    <!-- Fullscreen slide-in: points list (right) -->
    <div id="fs-points-panel">
        <!-- The live points panel stands here while the mode is on -->
    </div>
    <!-- Drag handle to resize the fullscreen points panel (a sibling, so the panel's own
         content comes and goes alone). Positioned at the panel's left edge via the width var. -->
    <div id="fs-panel-resizer"></div>
    `;
