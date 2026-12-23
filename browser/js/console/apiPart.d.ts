// The shape every window.stencil facade half returns: its members, plus the hand-over
// that gives them the frozen facade so `return stencil` chains (see stencilApi.ts flow).
export interface ApiPart {
  api: Record<string | symbol, unknown>;
  setFacade(facade: unknown): void;
}

// The view capabilities the facade drives, handed to createStencil by the composition root
// (ui/app/consolePorts.js); a member the facade reaches without them throws.
export interface ConsoleUi {
  motionPrefs(): { mode: string; drawing: string; multiWindow: boolean; speed: number; consoleSpeed: number };
  readonly MOTION_MODES: readonly string[];
  readonly DRAWING_STYLES: readonly string[];
  closeOpenModal(): void;
  lookSynced(): boolean;
  setLookSync(app: unknown, on: boolean): void;
  chatSide(): string;
  setChatSide(next: string): void;
  applyChatSide(transcriptEl: Element | null, side?: string): void;
  readonly CHAT_SIDE_SWAPPED: string;
  readonly SHOW_NAMES: readonly string[];
  activateShow(name: string, app: unknown, origin: unknown, opts?: { replace?: boolean }): unknown;
  showActive(name: string, app: unknown): boolean;
  setShow(name: string, app: unknown, on: boolean): void;
  closeLogoStage(): void;
  markOrigin(): unknown;
  enterCliMode(app: unknown): void;
  exitCliMode(app: unknown): void;
}
