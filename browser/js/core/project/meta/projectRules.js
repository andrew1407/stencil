// The refresh presets and expiry arithmetic are one rule shared with core/state/ProjectsStore.cpp
// (the browser's ProjectsStore stays its own localStorage-backed class); they cross as plain
// functions with epoch milliseconds as doubles (exact well past 2^53, no BigInt).
import { withHeapStrings } from '../../abi/coreMarshal.js';

export const projectRuleExports = [
  'stencil_projects_periodMs', 'stencil_projects_addPeriod', 'stencil_projects_shouldPersist',
  'stencil_projects_isExpired', 'stencil_projects_isExpiringSoon',
];

export const buildProjectRules = (mod) => {
  const cPeriodMs = mod.cwrap('stencil_projects_periodMs', 'number', ['number']);
  const cAddPeriod = mod.cwrap('stencil_projects_addPeriod', 'number', ['number', 'number']);
  const cShouldPersist = mod.cwrap('stencil_projects_shouldPersist', 'number', ['number', 'number']);
  const cIsExpired = mod.cwrap('stencil_projects_isExpired', 'number', ['number', 'number']);
  const cIsExpiringSoon = mod.cwrap('stencil_projects_isExpiringSoon', 'number', ['number', 'number']);
  // A meta whose expiresAt is no number (absent, null, a string) is "keep forever" on both sides;
  // a number crosses as is, and the core reads it as projectPeriods.expiryStamp does.
  const expiryOf = (meta) => (typeof meta?.expiresAt === 'number' ? meta.expiresAt : 0);

  return {
    projectPeriodMs: (period) => withHeapStrings(mod, [period], (p) => cPeriodMs(p)),
    projectAddPeriod: (from, period) => withHeapStrings(mod, [period], (p) => cAddPeriod(from, p)),
    projectShouldPersist: (activeId, temporary) => cShouldPersist(activeId != null ? 1 : 0, temporary ? 1 : 0) === 1,
    projectIsExpired: (meta, now) => cIsExpired(expiryOf(meta), now) === 1,
    projectIsExpiringSoon: (meta, now) => cIsExpiringSoon(expiryOf(meta), now) === 1,
  };
};
