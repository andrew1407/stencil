/** Wires a popup's outside closers a tick after its open (or at once with `defer: false`); returns their removal. */
export declare const dismissOn: (opts: {
  close: (e?: Event) => void;
  inside: (target: EventTarget | null) => boolean;
  press?: 'pointerdown' | 'mousedown';
  scroll?: boolean;
  blur?: boolean;
  defer?: boolean;
}) => () => void;
