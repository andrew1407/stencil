export interface ProjectThumbZoom {
  /** Wire hover-magnify preview on one project-row thumbnail element. */
  enableThumbZoom(thumbEl: Element): void;
  hideZoom(): void;
}

/** Magnified hover preview for project-row thumbnails; one reused floating element. */
export declare const createThumbZoom: () => ProjectThumbZoom;
/** Removes the one app-wide hover magnifier, if shown. */
export declare const hideThumbPreview: () => void;

/** Wires the hover magnifier over one chat thumbnail image. */
export declare const wireThumbPreview: (img: HTMLImageElement, caption?: string) => void;
