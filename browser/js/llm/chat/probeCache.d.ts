// The shared provider-status probe both chat surfaces' gears read (llm-contract.md §7).
import type { LlmSettings } from '../settings.js';
import type { ProbeResult } from '../client.js';

export declare const PROBE_TTL_MS: number;
export declare const cacheProbe: (settings: Partial<LlmSettings>, probe: ProbeResult) => void;
/** The cached probe for these settings while younger than PROBE_TTL_MS, else null. */
export declare const cachedProbe: (settings: Partial<LlmSettings>, now?: number) => ProbeResult | null;
export declare const forgetProbe: () => void;
/** The .conn-status class suffix: 'connecting' (no probe yet), 'connected', or 'error'. */
export declare const probeStatusClass: (probe: ProbeResult | null | undefined) => 'connecting' | 'connected' | 'error';
