// A clip's Frame row: the frame field and the scrub bar kept in step; moving either pauses the clip.
export interface FrameScrub {
  /** The Frame field's value in seconds — the field itself counts frames. */
  frameSeconds: () => number;
  /** Re-cap the field and the bar at the clip's last frame. */
  syncFrameBounds: () => void;
  /** Redraw the bar's fill and span it across the picture above it. */
  syncScrub: () => void;
  /** A landed seek names the frame on screen, unless a newer seek is already queued. */
  showLandedFrame: (el: HTMLVideoElement) => void;
  /** The button's face and label ("Play" / "Pause") from the clip's state. */
  syncPlay: () => void;
  /** Play muted and looping from the frame on screen, or pause there. */
  toggle: () => void;
}

export declare function createFrameScrub(args: {
  frameEl: HTMLInputElement;
  scrubEl: HTMLInputElement;
  /** The play/pause button left of the bar; the two share the bar's parent, which spans the picture. */
  playEl?: HTMLButtonElement | null;
  /** A <video> or a GIF player (gifPlayer.js). */
  video: () => HTMLVideoElement;
  /** The picture the bar spans. */
  media: () => HTMLElement;
  /** Default: always a clip. */
  isVideoSource?: () => boolean;
}): FrameScrub;
