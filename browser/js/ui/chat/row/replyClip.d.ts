// A reply clip in its bubble (llm-chat.md §14.6): the playing clip, its scrub bar and Frame field.
import type { ReplyPicture } from '../../../llm/generatedPictures.js';
import type { FrameScrub } from '../../clip/frameScrub.js';

export interface ReplyClip {
  /** The player (paused on its first frame), the play/pause + scrub bar row and the Frame row, in that order. */
  nodes: HTMLElement[];
  /** The current frame as a PNG picture of the clip's size. */
  still: () => ReplyPicture;
  /** Stops the player and frees what it holds; safe to call twice. */
  release: () => void;
  frame: FrameScrub;
}

export declare const replyClip: (pic: ReplyPicture, i: number) => ReplyClip;
