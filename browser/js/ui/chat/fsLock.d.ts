/** Whether a docked chat stays beside the canvas in fullscreen (true until the lock is clicked). */
export declare const chatPinned: () => boolean;
/** Wires the header lock: `mode()` is the chat's dock, `relayout()` re-announces its insets. Returns the unwire. */
export declare const wireChatFsLock: (deps: {
  host: HTMLElement | null;
  btn: HTMLButtonElement | null;
  mode: () => 'left' | 'right' | 'top' | 'bottom' | 'float';
  relayout?: () => void;
}) => () => void;
