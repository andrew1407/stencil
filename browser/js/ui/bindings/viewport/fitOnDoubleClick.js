// A double-click on the canvas or its margin fits the picture to the window, as the toolbar's fit button does (desktop
// twin: canvas/input/CanvasRelease.cpp). Never while drawing, nor on a control or a line, whose double-click erases it.
export const shouldFitOnDoubleClick = (app, target) =>
  !!app?.image && !app.isDrawing && !target?.closest?.('button, input, select, textarea, a, [role="button"]');

export function wireFitOnDoubleClick(app, vp) {
  vp?.addEventListener('dblclick', (e) => {
    // The middle button, or Alt with the left, fits wherever it lands; a plain one only where nothing else took it.
    const anywhere = e.button === 1 || (e.button === 0 && e.altKey);
    if (!anywhere && (e.button !== 0 || e.defaultPrevented || !shouldFitOnDoubleClick(app, e.target))) return;
    e.preventDefault();
    app.zoomPan.zoomToFit();
  });
}
