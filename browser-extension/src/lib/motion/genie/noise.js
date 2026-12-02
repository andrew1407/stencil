// The stable noise Neon's flicker and zigzag step by (neonLight.js) and the retrowave picture scatters its sky by
// (ui/retrowave/rules.js): pure, so a DOM-free table may use it. Desktop twin: support/genie/neonLight.hpp.

// A stable 0–1 noise per integer pair: the flicker and the zigzag change by step, not by frame rate.
export const hash = (a, b = 0) => { const s = Math.sin(a * 127.1 + b * 311.7) * 43758.5453; return s - Math.floor(s); };
