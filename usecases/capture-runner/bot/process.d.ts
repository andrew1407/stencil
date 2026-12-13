export function startBot(opts?: { readyMs?: number; env?: Record<string, string> }): Promise<{ stop(): Promise<void> }>;
