// The Stencil browser app's console API as types, generated from stencilApi.d.ts by
// tools/genTypings.mjs — "Stencil: Add facade typings to this workspace" writes it beside your JS.
// window.stencil — the console control API (README "Console API"). A frozen, hard-guarded
// facade over the live DrawingApp: every mutation routes through the same core methods
// the toolbar uses, most calls return the facade (or a Project / Line / Point) to chain.
type DrawingApp = unknown;
type CodecLine = unknown;
type LayoutPayload = unknown;
type WireCropRect = unknown;
type RefreshPeriod = unknown;
type ConnectSpec = unknown;
type TaggedRemoteProject = unknown;
type RemoteProjectMeta = unknown;
type LlmSettings = unknown;
type VariantResult = unknown;
type CopyProjectRequest = unknown;

interface XY { x: number; y: number; }
interface Size { width: number; height: number; }

/** Any CSS colour on write, normalised to hex on read. */
type ColorInput = string;
type LineStyle = 'solid' | 'dashed' | 'dotted';
type ImageFilter = 'none' | 'bw' | 'sepia' | 'invert' | 'contour' | 'custom';
type CompareMode = 'none' | 'original' | 'vertical' | 'horizontal';
/** Off, fullscreen inside the browser window, or the whole screen (stencil.FullscreenMode). */
type FullscreenModeName = 'none' | 'windowed' | 'fullscreen';
type Unit = 'cm' | 'mm' | 'in';
type DrawMode = 'line' | 'rect';
type MotionMode = 'particles' | 'water' | 'fire' | 'slide' | 'neon' | 'transition' | 'none';
type NotifyChannel = 'toast' | 'system';
type ExportVariant = 'current' | 'original' | 'tint' | 'split';
type ChatDock = 'left' | 'right' | 'top' | 'bottom' | 'float';
/** A logo show (logoStage.json) as a call, `<show>Mode` its on/off switch, `close`, `what` the words. */
type EasterEggsFacade = { readonly [show: string]: (() => Stencil) | boolean } & { [mode: `${string}Mode`]: boolean }
  & { readonly what: () => readonly string[]; readonly of: (word: string) => Stencil; readonly close: () => Stencil };

interface StencilSettings {
  /**
   * The colour new strokes are drawn in.
   *
   * ```js
   * stencil.lineColor = '#ff3b30';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  lineColor: ColorInput;
  /**
   * The colour of the points on a line.
   *
   * '' = points follow lineColor.
   *
   * ```js
   * stencil.pointColor = 'yellow';   // '' follows lineColor
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pointColor: ColorInput;
  /**
   * Stroke width, in pixels.
   *
   * ```js
   * stencil.thickness = 4;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  thickness: number;
  /**
   * Point radius, in pixels.
   *
   * ```js
   * stencil.pointSize = 6;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pointSize: number;
  /**
   * Solid, dashed or dotted strokes.
   *
   * ```js
   * stencil.lineStyle = 'dashed';   // solid | dashed | dotted
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  lineStyle: LineStyle;
  /**
   * Whether points are drawn — the alias of showPoints.
   *
   * Alias of showPoints.
   *
   * ```js
   * stencil.pointStyle = false;   // the alias of showPoints
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pointStyle: boolean;
  /**
   * Whether points are drawn on top of the lines.
   *
   * ```js
   * stencil.showPoints = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  showPoints: boolean;
  /**
   * Whether the strokes themselves are drawn.
   *
   * ```js
   * stencil.showLines = false;   // points alone
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  showLines: boolean;
  /**
   * The tint over the picture.
   *
   * ```js
   * stencil.filter = 'sepia';   // none | bw | sepia | invert | contour | custom
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  filter: ImageFilter;
  /**
   * How the original is shown beside the edit.
   *
   * ```js
   * stencil.compareMode = 'vertical';   // none | original | vertical | horizontal
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  compareMode: CompareMode;
  /**
   * Where the comparison divider sits.
   *
   * Divider position 0..1 for the split modes.
   *
   * ```js
   * stencil.compareSplit = 0.35;   // 0..1
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  compareSplit: number;
  /**
   * The tint colour a custom filter uses.
   *
   * ```js
   * stencil.apply({ filter: 'custom', filterColor: '#1e63c8' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  filterColor: ColorInput;
  /**
   * The unit lengths are typed and read in.
   *
   * ```js
   * stencil.unit = 'cm';   // cm | mm | in
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  unit: Unit;
  /**
   * The page format the picture is measured against.
   *
   * Case-insensitive ISO name ('a3', 'B5', 'c10') or 'custom'.
   *
   * ```js
   * stencil.pageSize = 'A4';   // or 'custom', with pageWidth/pageHeight
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pageSize: string;
  /**
   * Custom page width, in centimetres.
   *
   * cm; applies when pageSize === 'custom'.
   *
   * ```js
   * stencil.pageSize = 'custom';
   * stencil.pageWidth = 21;     // cm
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pageWidth: number;
  /**
   * Custom page height, in centimetres.
   *
   * ```js
   * stencil.pageHeight = 29.7;   // cm
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pageHeight: number;
  /**
   * How the picture's pixels map onto the page.
   *
   * Case-insensitive. Changes the page measurements only; the canvas never stretches. `crop` is the default.
   *
   * ```js
   * stencil.pageFit = 'placePortrait';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pageFit: 'crop' | 'fitPortrait' | 'fitLandscape' | 'placePortrait' | 'placeLandscape';
  /**
   * Where a place* fit sets the picture on its page.
   *
   * Case-insensitive; read only by placePortrait and placeLandscape.
   *
   * ```js
   * stencil.pageAnchor = 'bottomLeft';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  pageAnchor: 'center' | 'bottomLeft' | 'bottomRight' | 'topLeft' | 'topRight' | 'bottomCenter' | 'topCenter' | 'leftCenter' | 'rightCenter';
  /**
   * Whether the editor wears its dark theme.
   *
   * ```js
   * stencil.darkTheme = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  darkTheme: boolean;
  /**
   * The accent the whole editor takes.
   *
   * A preset key persists + syncs; a hex is a custom accent for THIS page only.
   *
   * ```js
   * stencil.mainTheme = '#7c3aed';   // a preset key, or any hex
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  mainTheme: string;
  /**
   * Every accent preset there is to choose from.
   *
   * ```js
   * stencil.mainTheme = stencil.mainThemes[0];
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly mainThemes: string[];
  /**
   * The open project's own accent colour.
   *
   * Active project's accent colour; '' = neutral. Throws without an active project.
   *
   * ```js
   * stencil.projectColor = '#4ec9b0';   // '' is neutral
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  projectColor: string;
  /**
   * The open project’s description.
   *
   * ```js
   * stencil.description = 'Roof survey, north face.';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  description: string;
  /**
   * The open project’s keywords, which the project search reads.
   *
   * Read: string[]. Write one keyword per array entry (a keyword may be several words), or a comma/newline separated string.
   *
   * ```js
   * stencil.keywords = 'roof survey, north face';   // two keywords
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  keywords: string[] | string;
  /**
   * Whether a drag draws a line or a rectangle.
   *
   * ```js
   * stencil.drawMode = 'rect';   // line | rect
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  drawMode: DrawMode;
  /**
   * How long a press must be held before it starts drawing.
   *
   * ms, clamped 100–3000.
   *
   * ```js
   * stencil.holdDrawDelay = 400;   // ms, 100..3000
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  holdDrawDelay: number;
  /**
   * Whether a coordinate may be typed as a formula.
   *
   * ```js
   * stencil.allowFormulas = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  allowFormulas: boolean;
  /**
   * The formula the x coordinate is computed from.
   *
   * ```js
   * stencil.formulaX = 'x * 2';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  formulaX: string;
  /**
   * The formula the y coordinate is computed from.
   *
   * ```js
   * stencil.formulaY = 'y + 10';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  formulaY: string;
  /**
   * How a stroke draws: 'particles' (the default), 'neon', 'transition' or 'none'; true / false set the default / 'none'.
   *
   * ```js
   * stencil.drawingAnimations = 'neon';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  drawingAnimations: 'particles' | 'neon' | 'transition' | 'none' | boolean;
  /**
   * Every drawing animation there is to choose from.
   *
   * ```js
   * stencil.drawingAnimations = stencil.drawingStyles[1];
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly drawingStyles: ('particles' | 'neon' | 'transition' | 'none')[];
  /**
   * Which motion the interface uses.
   *
   * ```js
   * stencil.motionMode = 'water';   // particles | water | fire | slide | none
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  motionMode: MotionMode;
  /**
   * Every motion mode there is to choose from.
   *
   * ```js
   * stencil.motionMode = stencil.motionModes.at(-1);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly motionModes: MotionMode[];
  /**
   * How fast windows, menus, tooltips, list rows and chat messages open and close.
   *
   * 0.1 is the slowest and 1 the fastest; a value outside that is clamped. The default 0.37 plays every animation at its tuned pace.
   *
   * ```js
   * stencil.motionSpeed = 0.6;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  motionSpeed: number;
  /**
   * How fast the console windows type their answers in.
   *
   * 0.01 is the slowest and 1 instant; a value outside that is clamped. The default 0.5 plays the typewriter at its tuned pace.
   *
   * ```js
   * stencil.consoleSpeed = 0.8;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  consoleSpeed: number;
  /** Many windows open at once: no backdrop, and a click outside closes none. Off, one window
   *  at a time dims and blurs the page behind it. */
  /**
   * Keep several windows open side by side.
   *
   * Nothing is dimmed or blurred, a click outside closes none, and the editor stays usable behind them. Off, one window at a time dims and blurs the page behind it.
   *
   * ```js
   * stencil.multiWindow = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  multiWindow: boolean;
  /**
   * Wear one look in every tab of this browser.
   *
   * On, the theme, the accent, the skin, the motion, the top menu and the drawing defaults of this tab are every tab's, and a change in one shows in all. Off, the default, a change stays in its tab.
   *
   * ```js
   * stencil.syncVisuals = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  syncVisuals: boolean;
  /**
   * Where a notice shows: in the app, or as the browser's own notifications.
   *
   * 'toast' is the corner stack in the page, the default. 'system' hands every notice to the browser's Notification API; the Visuals dialog asks for that permission, and while it is not granted the toasts show the notice instead.
   *
   * ```js
   * stencil.notifyChannel = 'system';   // toast | system
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  notifyChannel: NotifyChannel;
  /**
   * The fill inside a closed shape.
   *
   * ```js
   * stencil.fillColor = 'aqua';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  fillColor: ColorInput;
  /**
   * The glow around a selected line.
   *
   * ```js
   * stencil.selectionGlow = '#ffd54a';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  selectionGlow: ColorInput;
  /**
   * The ring drawn around a hovered point.
   *
   * ```js
   * stencil.hoverRing = '#7c3aed';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  hoverRing: ColorInput;
  /**
   * The ring drawn around the focused control.
   *
   * ```js
   * stencil.focusRing = '#1e63c8';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  focusRing: ColorInput;
  /**
   * The language voice input is recognised in.
   *
   * 'default' (English) or a BCP-47 tag.
   *
   * ```js
   * stencil.voiceInputLanguage = 'uk-UA';   // or 'default'
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  voiceInputLanguage: string;
  /**
   * How much silence ends a spoken turn.
   *
   * ms, clamped 500–10000.
   *
   * ```js
   * stencil.voiceSilenceMs = 1500;   // ms, 500..10000
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  voiceSilenceMs: number;
}

interface TooltipSections { enabled: boolean; page: boolean; screen: boolean; coords: boolean; }

/** One {x,y} of a line; lineIdx -1 is the in-progress line. */
interface Point {
  readonly lineIdx: number;
  readonly ptIdx: number;
  x: number | undefined; y: number | undefined;
  apply(opts?: { x?: number; y?: number; size?: number }): Point;
  move(delta?: { x?: number; y?: number }): Point;
  /** Empties the line → the line is dropped; returns the owning Line, else the facade. */
  remove(): Line | Stencil;
}

interface Line {
  readonly idx: number;
  readonly points: Point[];
  color: string | undefined;
  /** Reads the colour the points actually draw in; null/'' clears back to the stroke. */
  pointColor: string | undefined;
  thickness: number | undefined;
  pointSize: number | undefined;
  style: string | undefined;
  fillColor: string | undefined;
  /** The Lines tab's label, trimmed and capped at LIMITS.lineNameMax; '' = unnamed. */
  name: string;
  /** A hidden line stays in the list and the layout but is neither drawn, exported nor hit. */
  hidden: boolean;
  hide(): Line;
  show(): Line;
  apply(opts?: { color?: ColorInput; pointColor?: ColorInput; thickness?: number; pointSize?: number; style?: LineStyle | string; fillColor?: ColorInput | 'transparent'; name?: string; hidden?: boolean }): Line;
  move(delta?: { x?: number; y?: number }): Line;
  /** Degrees clockwise around `pivot`, else the bounding-box centre. */
  rotate(deg: number, pivot?: Partial<XY>): Line;
  add(point: XY, at?: { neighbour?: number | XY; after?: boolean }): Line;
  remove(indexOrPoint: number | XY | Point): Line;
  /** Append another line's points and drop it. */
  join(other: Line): Line;
}

/** A Date, epoch ms, a parseable date string, or 0/null = keep forever. */
type ExpiryInput = Date | number | string | null;

/** One registry row, or this tab's incognito editor (id null). */
interface Project {
  readonly id: string | null;
  readonly incognito: boolean;
  readonly isOpened: boolean;
  expiresAt: number | null | ExpiryInput;
  expirationDate: Date | null | ExpiryInput;
  readonly isExpired: boolean;
  refreshPeriod: RefreshPeriod;
  autoRefresh: boolean;
  readonly size: { image: Size | null };
  name: string | null;
  color: string;
  /** The project's description, as the Description window edits it; '' clears it. */
  description: string;
  /** One array entry per keyword (which may be several words); a string splits on commas and newlines. */
  keywords: string[] | string;
  readonly blank: boolean;
  readonly fromFile: boolean;
  /** null for a non-blank project; assigning recolours a blank in place. */
  blankColor: string | null;
  addKeywords(...kw: (string | string[])[]): Project;
  removeKeywords(...kw: (string | string[])[]): Project;
  /** Settable on the active project only. */
  imageName: string | null;
  readonly layout: LayoutPayload | undefined;
  source: string | null;
  resource: string | null;
  renew(): Project;
  /** A free-form duration ('days 23', 'fortnight', 'off'); no argument returns the help text. */
  expire(spec?: string): Project | string;
  keepForever(): Project;
  close(opts?: { fully?: boolean }): Project;
  open(): Project;
  remove(): null;
  moveToServer(address: string): Promise<string>;
  copyToServer(address: string, opts?: { name?: string }): Promise<string>;
  /** "Make a copy": the new local project, or null for an incognito or server copy. */
  copy(opts: CopyProjectRequest): Promise<Project | null>;
}

interface LlmFacade {
  provider: LlmSettings['provider'];
  baseUrl: string;
  model: string;
  /** openai-compat: the stored key. anthropic: write-only — held for this tab's session, read back as '[redacted]' ('' when none). */
  apiKey: string;
  serverUrl: string;
  /** When the anthropic session key lapses, epoch ms; 0 when none is held. */
  readonly keyExpiresAt: number;
  /** Drops the anthropic session key now. */
  forgetKey(): Stencil;
  /** Partial update; unknown providers / non-http(s) URLs throw. */
  setup(opts?: Partial<LlmSettings>): Stencil;
}

interface ChatTurnResult { reply: string; warnings: string[]; results: VariantResult[]; chatOnly?: boolean; }
interface ChatFacade {
  open(): Stencil;
  close(): Stencil;
  dock(mode: ChatDock): Stencil;
  readonly isOpen: boolean;
  /** Settled transcript copies: no raw model JSON, no error cards, no in-flight row. */
  readonly history: { role: 'user' | 'assistant'; text: string }[];
  /** True when a turn was actually running. */
  abort(): boolean;
  /** Throws mid-turn. */
  clear(): Stencil;
  readonly isSending: boolean;
  swapSides: boolean;
  voiceInput: boolean;
}

interface CropSpec {
  x1?: number | string; y1?: number | string; x2?: number | string; y2?: number | string;
  landscape?: boolean;
  /** 'W:H' — shrinks one dimension about its centre to fit. */
  aspect?: string;
  /** Grow/shrink about the centre; exclusive with the edge tokens. */
  scale?: number;
}

interface LoadOptions {
  source?: string;
  resource?: string;
  name?: string;
  /** Seconds into a video. */
  frame?: number;
  usePoster?: boolean;
  crop?: CropSpec | Record<string, unknown>;
  /** Also create+link the project on that connected server. */
  address?: string;
  incognito?: boolean;
}

interface ApplyOptions extends Partial<StencilSettings> {
  /** Alias for pageSize. */
  page?: string;
  showTooltip?: boolean;
  tooltip?: Partial<TooltipSections>;
  fullscreen?: boolean;
  incognito?: boolean;
  zoom?: number;
  layout?: LayoutPayload | string;
  crop?: CropSpec;
  move?: { x?: number; y?: number };
}

interface LayoutInstallOptions { mode?: 'replace' | 'combine'; history?: boolean; }
/** The extension's editor-page API; the extension owns the shape (browser-extension/README.md). */
interface ExtensionEditorApi {
  editors(): Promise<unknown[]>;
  focus(tabId: number): Promise<unknown>;
  tabs(): Promise<unknown[]>;
  images(tabId: number): Promise<unknown[]>;
  open(index: number): Promise<unknown>;
  readonly current: Promise<unknown>;
  [member: string]: unknown;
}

/** stencil.pair — serverless co-editing over WebRTC (contracts/pair). */
interface PairFacade {
  /** idle · hosting · joining · joined · ended */
  readonly status: string;
  readonly role: '' | 'host' | 'guest';
  /** The host's pair address, `https://<linkId>.pair.invalid`. */
  readonly address: string;
  readonly peers: { id: string; name: string; kind: string; verification: string; tabId: string; access: 'edit' | 'view' }[];
  readonly shared: string[];
  /** As host: guests follow this editor — open what it opens, clear when it clears (contract §6a). On unless turned off. */ follow: boolean;
  /** As host: one assistant chat for every guest, answered here (contract §6c); off unless turned on. */ shareChat: boolean;
  /** Eight digits both sides show; equal codes mean nothing sits between them. */
  readonly verification: string;
  /** As guest, what the host lets this tab do (contracts/pair §6b). */
  readonly access: 'edit' | 'view';
  /** '' = no STUN (same host and LAN only). */
  stun: string;
  /** The TURN relay held for this session (contract §8): its address, username and expiry, never the password. */
  readonly turn: { url: string; username: string; expiresAt: number } | null;
  /** Holds a TURN relay's login for this session (`turn:host[:port]`, UDP); never saved, never in a code. */
  setTurn(url: string, username: string, password: string): PairFacade;
  forgetTurn(): PairFacade;
  host(ids?: string | string[]): Promise<PairFacade>;
  share(id: string): Promise<PairFacade>;
  unshare(id: string): PairFacade;
  /** The invite code; its guest joins with `access` (a viewer unless 'edit', pair.json's default). */
  invite(access?: 'edit' | 'view'): Promise<string>;
  /** As host, what joined guest `id` may do from now on; false for no such guest. Throws on another word. */
  setAccess(id: string, access: 'edit' | 'view'): boolean;
  /** As host, joined guest `id` leaves alone, told it was removed; the others stay. False for no such guest. */
  remove(id: string): boolean;
  accept(answerCode: string): Promise<{ peerName: string; verification: string }>;
  join(offerCode: string): Promise<string>;
  tabs(): Promise<{ id: string; name: string }[]>;
  /** Invites another tab of this browser; its guest joins with `access` (a viewer unless 'edit'). */
  inviteTab(tabId: string, access?: 'edit' | 'view'): Promise<{ peerName: string; verification: string }>;
  leave(): Stencil;
}

/** The facade's servers half: connections, server projects and direct pairing. */
interface StencilServers {
  /**
   * Connect to a collaboration server.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.connect('https://stencil.example');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  connect(urlOrUrls: ConnectSpec | ConnectSpec[]): Promise<Stencil>;
  /**
   * Drop one connection, or all of them.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.disconnect('https://stencil.example');   // no argument drops them all
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  disconnect(url?: string): Stencil;
  /**
   * Open every saved connection again.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.reconnect();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  reconnect(): Promise<Stencil>;
  /**
   * The servers this editor is talking to.
   *
   * ```js
   * console.log(stencil.connections);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly connections: string[];
  /**
   * Every project the connected servers hold.
   *
   * ```js
   * const remote = await stencil.serverProjects();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  serverProjects(): Promise<TaggedRemoteProject[]>;
  /**
   * Take a server project and keep it here instead.
   *
   * ```js
   * const id = await stencil.moveServerProjectToLocal(remote[0]);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  moveServerProjectToLocal(meta: RemoteProjectMeta): Promise<string>;
  /**
   * Copy a server project into this browser.
   *
   * ```js
   * await stencil.copyServerProjectToLocal(remote[0], { name: 'a copy' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyServerProjectToLocal(meta: RemoteProjectMeta, opts?: { name?: string }): Promise<string>;
  /**
   * Copy a server project into an unlinked incognito editor.
   *
   * ```js
   * await stencil.copyServerProjectToIncognito(remote[0], { newTab: true });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyServerProjectToIncognito(meta: RemoteProjectMeta, opts?: { newTab?: boolean }): Promise<unknown>;
  /**
   * Put the incognito project on a server.
   *
   * ```js
   * await stencil.publishIncognito('https://stencil.example');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  publishIncognito(address: string): Promise<unknown>;
  /**
   * Co-edit with another Stencil directly, no server between.
   *
   * pair.host() shares the open project; pair.invite() gives a code to hand over and pair.accept(answer) lets that guest in. A guest calls pair.join(code) and sends back the answer it returns. pair.tabs() and pair.inviteTab(id) pair with another tab of this browser. pair.verification is the eight-digit code both sides show; a host's pair.setAccess(id, 'view' or 'edit') sets what one guest of pair.peers may do and pair.remove(id) disconnects it alone; pair.leave() ends the pairing.
   *
   * ```js
   * const code = await stencil.pair.invite();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly pair: PairFacade;
}

interface Stencil extends StencilSettings, StencilServers {
  /**
   * The browser extension’s editor hooks, or null when none is there.
   *
   * ```js
   * if (stencil.extension) await stencil.extension.crop();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly extension: ExtensionEditorApi | null;
  /**
   * Every toolbar control at once, as one object.
   *
   * ```js
   * const { filter, thickness } = stencil.settings;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly settings: StencilSettings;
  /**
   * The fullscreen mode: 'none', 'windowed' (inside the browser window) or 'fullscreen' (the whole screen).
   *
   * Use stencil.FullscreenMode for the words. Setting a mode enters it, switches between the two, or leaves with 'none'; any other value, true or false included, throws. The whole screen can be refused without a click, and then it shows in the window.
   *
   * ```js
   * stencil.fullscreen = stencil.FullscreenMode.WINDOWED;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  fullscreen: FullscreenModeName;
  /**
   * Whether any fullscreen mode is on: stencil.fullscreen !== 'none'.
   *
   * ```js
   * if (stencil.isFullscreen) stencil.fullscreen = 'none';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly isFullscreen: boolean;
  /**
   * The three fullscreen modes, frozen: NONE, WINDOWED and FULLSCREEN.
   *
   * ```js
   * stencil.fullscreen = stencil.FullscreenMode.FULLSCREEN;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly FullscreenMode: Readonly<{ NONE: 'none'; WINDOWED: 'windowed'; FULLSCREEN: 'fullscreen' }>;
  /**
   * Whether this session is kept out of the store.
   *
   * Turning on needs a blank editor; turning off with work on screen promotes it to a project.
   *
   * ```js
   * stencil.incognito = true;   // needs a blank editor
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  incognito: boolean;
  /**
   * The loaded picture’s size, or undefined before one is.
   *
   * ```js
   * const { width, height } = stencil.imageSize ?? {};
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly imageSize: Size | undefined;
  /**
   * The crop rectangle in the rotated original’s pixels.
   *
   * Rotated-original px, {x,y,w,h}; null before an image loads.
   *
   * ```js
   * const { x, y, w, h } = stencil.cropRect ?? {};
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly cropRect: (Required<WireCropRect>) | null;
  /**
   * How far the picture is tilted, or null when it is not.
   *
   * Degrees run clockwise; dx and dy are the shift the pivot left behind, in picture pixels (stencil.tilt() sets it).
   *
   * ```js
   * const deg = stencil.imageTurn?.degrees ?? 0;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly imageTurn: { degrees: number; dx: number; dy: number } | null;
  /**
   * Whether the picture is shown mirrored left to right.
   *
   * True while the picture is shown mirrored left↔right (stencil.flipImage() toggles it).
   *
   * ```js
   * if (stencil.mirrored) stencil.flipImage();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly mirrored: boolean;
  /**
   * Turn the incognito session into a saved project.
   *
   * ```js
   * const id = stencil.promoteIncognito();   // null if there was nothing to keep
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  promoteIncognito(): string | null;
  /**
   * Which sections the coordinate tooltip shows.
   *
   * ```js
   * if (stencil.tooltip.coords) console.log("coordinates are shown");
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly tooltip: TooltipSections;
  /**
   * Every line on the picture.
   *
   * ```js
   * console.log(stencil.lines.length, "lines");
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly lines: Line[];
  /**
   * The points of the line the editor is working on.
   *
   * The current line's points: in-progress, else coord-table line, else last line.
   *
   * ```js
   * const [first] = stencil.points;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly points: Point[];
  /**
   * Every action and the key combination that fires it.
   *
   * ```js
   * console.log(stencil.shortcuts.undo);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly shortcuts: Record<string, string>;
  /**
   * Give an action a different key combination.
   *
   * `oldRef` is an action id or its current combo. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.changeShortcut('undo', 'Alt+Z');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  changeShortcut(oldRef: string, newCombo: string): Stencil;

  // Projects
  /**
   * The project on screen, or null in a blank editor.
   *
   * ```js
   * console.log(stencil.current?.name);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly current: Project | null;
  /**
   * The projects open in this browser.
   *
   * ```js
   * for (const p of stencil.openedProjects) console.log(p.name);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly openedProjects: Project[];
  /**
   * The projects put away but not deleted.
   *
   * ```js
   * console.log(stencil.archivedProjects.length);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly archivedProjects: Project[];
  /**
   * The projects this incognito session holds.
   *
   * ```js
   * console.log(stencil.incognitoProjects.map((p) => p.name));
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly incognitoProjects: Project[];
  /**
   * The projects, narrowed to the kind you ask for.
   *
   * ```js
   * const archived = stencil.getProjects({ archived: true });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  getProjects(opts?: { archived?: boolean; incognito?: boolean }): Project[];
  /**
   * One project by its name, or null.
   *
   * ```js
   * const p = stencil.getProjectByName('roof-survey');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  getProjectByName(name: string): Project | null;
  /**
   * Every project tagged with any of these keywords.
   *
   * ```js
   * stencil.getProjectsByKeyword('roof', 'survey');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  getProjectsByKeyword(...keywords: (string | string[])[]): Project[];
  /**
   * Read or set how long a project lives before it is cleared.
   *
   * ```js
   * stencil.expire('days 30');   // no argument returns the help text
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  expire(spec?: string): Project | string;
  /**
   * Make a copy of what the editor shows as <name>-copy: the image only, with its layout, or the whole project; the new local project, or null for an incognito or server copy.
   *
   * ```js
   * const copy = await stencil.copyProject({ what: 'layout', open: 'here' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyProject(opts: CopyProjectRequest): Promise<Project | null>;
  /**
   * Close the project open here, leaving an empty editor; it stays saved in Projects.
   *
   * Asks nothing, as Project.close() does, and throws when no project is open. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.closeProject();   // { fully: true } also closes the tab
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  closeProject(opts?: { fully?: boolean }): Stencil;

  // Assistant
  /**
   * The assistant’s settings — provider, model, key.
   *
   * ```js
   * stencil.llm.model = 'claude-sonnet-5';
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly llm: LlmFacade;
  /**
   * Ask the assistant for an edit, and let it act.
   *
   * ```js
   * const { reply } = await stencil.prompt('make it sepia and crop 10%');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  prompt(text: string, opts?: { images?: string | string[] }): Promise<ChatTurnResult>;
  /**
   * The chat panel: its history, its dock, its turns.
   *
   * ```js
   * stencil.chat.dock('right');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly chat: ChatFacade;

  // Windows
  /**
   * Every window that can be opened by title.
   *
   * ```js
   * console.log(stencil.windows);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly windows: string[];
  /**
   * Open a window by its title.
   *
   * By title, case/punctuation-free; a hotkey id works too. Already open ⇒ no-op. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openWindow('crop');   // by title, case and punctuation free
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openWindow(title: string): Stencil;
  /**
   * Close whichever window is open.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.closeWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  closeWindow(): Stencil;
  /**
   * The open window’s title, or null.
   *
   * ```js
   * if (stencil.openedWindow === 'Crop') stencil.closeWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly openedWindow: string | null;
  /**
   * Open the projects list.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openProjectsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openProjectsWindow(): Stencil;
  /**
   * Open the server projects window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openServersWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openServersWindow(): Stencil;
  /**
   * Open the connections window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openConnectionsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openConnectionsWindow(): Stencil;
  /**
   * Open the links window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openLinksWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openLinksWindow(): Stencil;
  /**
   * Open the project description window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openDescriptionWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openDescriptionWindow(): Stencil;
  /**
   * Open the project keywords window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openKeywordsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openKeywordsWindow(): Stencil;
  /**
   * Open the assistant’s settings.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openAssistantSettingsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openAssistantSettingsWindow(): Stencil;
  /**
   * Open the keyboard shortcuts window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openShortcutsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openShortcutsWindow(): Stencil;
  /**
   * Open the visuals window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openVisualsWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openVisualsWindow(): Stencil;
  /**
   * Open the console window, beside whatever is up.
   *
   * A window that blocks nothing: it takes the slash commands over the open project and closes only from its own Close or /exit. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openConsoleWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openConsoleWindow(): Stencil;
  /**
   * Open the help window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openHelpWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openHelpWindow(): Stencil;
  /**
   * Open the image chooser.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openImageWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openImageWindow(): Stencil;
  /**
   * Open the crop window.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openCropWindow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openCropWindow(): Stencil;
  /**
   * The logo shows, one call each.
   *
   * Each call opens its show over the bare window; Escape or a click on the page ends it, as does EasterEggs.close(). EasterEggs.what() lists the words a keyboard can spell, and EasterEggs.of(word) runs one. EasterEggs.cliMode switches the secret CLI mode on and off; while it is on, the members that open a window, move the chat, go fullscreen or change a look or motion setting throw.
   *
   * ```js
   * stencil.EasterEggs.neonOn();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly EasterEggs: EasterEggsFacade;

  // Editor actions
  /**
   * Turn the picture a quarter-turn anticlockwise.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.rotateLeft();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  rotateLeft(): Stencil;
  /**
   * Turn the picture a quarter-turn clockwise.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.rotateRight().apply({ filter: 'sepia' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  rotateRight(): Stencil;
  /**
   * Tilt the whole picture by any angle, clockwise for a positive one.
   *
   * Turns about `at` in picture pixels, or the centre. The picture keeps its size, what the turn uncovers goes transparent, and the lines turn along, stopping where one would leave the picture: one undo step. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.tilt(7.5).tilt(-30, { x: 120, y: 80 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  tilt(degrees: number, at?: { x: number; y: number } | null): Stencil;
  /**
   * Rotate one drawn line by any angle, clockwise for a positive one.
   *
   * `n` counts from 1 in drawing order, or back from -1, the last (stencil.lines counts from 0). Turns about `at` in picture pixels, or the line's own centre, stopping where the line would leave the picture: one undo step. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.rotateLine(1, 30).rotateLine(-1, 90, { x: 120, y: 80 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  rotateLine(n: number, degrees: number, at?: { x: number; y: number } | null): Stencil;
  /**
   * Mirror the whole picture left to right.
   *
   * The crop and every line follow, as one undo step. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.flipImage().rotateRight();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  flipImage(): Stencil;
  /**
   * Mirror the selected line left to right.
   *
   * Turns the selection about its bbox centre; with no selection it does nothing. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.flipH();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  flipH(): Stencil;
  /**
   * Mirror the selected line top to bottom.
   *
   * Turns the selection about its bbox centre; with no selection it does nothing. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.flipV();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  flipV(): Stencil;
  /**
   * Take back the last edit.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.undo();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  undo(): Stencil;
  /**
   * Put back an edit that was taken away.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.redo();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  redo(): Stencil;
  /**
   * Begin a line.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.startDrawing();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  startDrawing(): Stencil;
  /**
   * Finish the line being drawn.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.stopDrawing();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  stopDrawing(): Stencil;
  /**
   * Whether a line is being drawn right now.
   *
   * ```js
   * stencil.drawing = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  drawing: boolean;
  /**
   * Whether the assistant is listening.
   *
   * Hands-free voice chat; throws where the browser has no speech recognition.
   *
   * ```js
   * stencil.voiceChat = true;   // throws where the browser cannot listen
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  voiceChat: boolean;
  /**
   * Take every line off the picture.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.clearLines();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  clearLines(): Stencil;
  /**
   * Pan the picture under the viewport.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.move({ x: -40, y: 0 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  move(delta?: { x?: number; y?: number }): Stencil;
  /**
   * Zoom by a step, about a point that stays put.
   *
   * A relative step; `point` (image px) stays fixed on screen. Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.zoom(0.25, { x: 200, y: 150 });   // the point stays put
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  zoom(amount: number, point?: Partial<XY>): Stencil;
  /**
   * The zoom factor, read or set outright.
   *
   * ```js
   * stencil.zoomLevel = 1;   // 100%
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  zoomLevel: number;
  /**
   * Fit the whole picture in the viewport.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.zoomFit();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  zoomFit(): Stencil;
  /**
   * Apply a batch of settings in one go.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.apply({ filter: 'bw', lineColor: '#ff3b30', thickness: 4 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  apply(opts?: ApplyOptions): Stencil;

  // Export / layout
  /**
   * Save the picture as a file.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.downloadImage('split');   // current | original | tint | split
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  downloadImage(variant?: ExportVariant): Stencil;
  /**
   * Put the layout on the clipboard.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.copyLayout();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyLayout(): Stencil;
  /**
   * Copy the picture.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.copyImage();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyImage(variant?: ExportVariant): Stencil;
  /**
   * Put the picture on the clipboard.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.copyImageToClipboard('original');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  copyImageToClipboard(variant?: ExportVariant): Stencil;
  /**
   * Share the picture the way the browser offers.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.shareImage();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  shareImage(): Stencil;
  /**
   * Open this project in another Stencil front-end.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.openIn();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openIn(): Stencil;
  /**
   * Save the layout as a file.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.downloadLayout();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  downloadLayout(): Stencil;
  /**
   * Read the layout on the picture, or paste one over it.
   *
   * Read: the current layout. Write: the paste path (prompts over an existing layout).
   *
   * ```js
   * const layout = stencil.layout;
   * stencil.layout = layout;   // paste it back
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  layout: LayoutPayload | string | undefined;
  /**
   * Install a layout, combining with or replacing what is there.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.applyLayout(layout, { mode: 'replace' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  applyLayout(data: LayoutPayload | string, opts?: LayoutInstallOptions): Stencil;
  /**
   * Put lines on the picture directly.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.setLines([{ points: [{ x: 10, y: 10 }, { x: 90, y: 90 }] }], { mode: 'combine' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  setLines(lines: readonly Partial<CodecLine>[], opts?: LayoutInstallOptions): Stencil;
  /**
   * Write the project out as a .stencil file.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.saveProjectFile({ includeTheme: true });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  saveProjectFile(opts?: { includeTheme?: boolean }): Promise<Stencil>;
  /**
   * Open a .stencil project.
   *
   * A File, the raw JSON text, or nothing for a picker. Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.openProjectFile();   // no argument opens a picker
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  openProjectFile(fileOrText?: File | string): Promise<Stencil>;
  /**
   * Whether edits are written back to the linked file as they happen.
   *
   * ```js
   * stencil.liveSync = true;
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  liveSync: boolean;
  /**
   * The file this project is synced with, or null.
   *
   * ```js
   * console.log(stencil.linkedFile);
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  readonly linkedFile: string | null;
  /**
   * Write the project to its linked file now.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.syncNow();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  syncNow(): Promise<Stencil>;
  /**
   * Delete the linked file and unlink the project.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.deleteProjectFile();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  deleteProjectFile(): Promise<Stencil>;

  // Session
  /**
   * Start a blank editor.
   *
   * ```js
   * stencil.newEditor();   // { address } also links it to a server
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  newEditor(opts?: { address?: string }): Stencil | Promise<Stencil>;
  /**
   * Make a blank page of a colour and a size.
   *
   * Resolves to the facade, so calls chain with `await`. Over a server project it asks before replacing the picture its peers see; `confirm: false` skips the question.
   *
   * ```js
   * await stencil.blank('#ffffff', { size: { width: 1200, height: 800 } });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  blank(color?: ColorInput, opts?: { size?: Partial<Size>; address?: string; confirm?: boolean }): Promise<Stencil>;
  /**
   * Save the project as it stands.
   *
   * ```js
   * await stencil.save();
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  save(): Stencil | Promise<Stencil>;
  /**
   * Load a picture, or a video frame, from a URL.
   *
   * Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.load('https://example.com/roof.png');
   * await stencil.load(videoUrl, { frame: 3 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  load(url: string, opts?: LoadOptions): Promise<Stencil>;

  // Crop / coordinates
  /**
   * Cut the picture down.
   *
   * Hands the facade back, so calls chain.
   *
   * ```js
   * stencil.crop({ x1: '10%', x2: '-10%', aspect: '3:2' });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  crop(spec?: CropSpec): Stencil;

  /**
   * Run a .stc script against the open project.
   *
   * Run a .stc script against the open project (contracts/stc/stc-contract.md). Resolves to the facade, so calls chain with `await`.
   *
   * ```js
   * await stencil.execScript('@crop 10%\n@filter sepia\n');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  execScript(text: string): Promise<Stencil>;
  /**
   * Check a .stc without running it, and hand back its diagnostics.
   *
   * Parse only: the formatted diagnostics an editor would underline.
   *
   * ```js
   * const problems = stencil.checkScript('@filtre bw\n');
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  checkScript(text: string, file?: string): string[];
  /**
   * Turn image pixels into page coordinates.
   *
   * ```js
   * const onPage = stencil.px2Page({ x: 120, y: 240 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  px2Page(p: XY): XY;
  /**
   * Turn page coordinates into image pixels.
   *
   * ```js
   * const inPixels = stencil.page2Px({ x: 5, y: 7 });
   * ```
   *
   * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api)
   */
  page2Px(p: XY): XY;
}

/**
 * The browser app's console control API, installed by the page as `window.stencil`.
 *
 * A frozen, guarded facade over the live editor: every mutation goes through the same core
 * methods the toolbar uses, and most calls hand the facade back, so they chain.
 *
 * ```js
 * stencil.rotateRight().apply({ filter: 'sepia' });
 * ```
 *
 * [Stencil console API](https://github.com/andrew1407/stencil/blob/main/browser/README.md#console-api) · [the .stc language](https://github.com/andrew1407/stencil/blob/main/contracts/stc/stc-contract.md)
 */
declare var stencil: Stencil;
