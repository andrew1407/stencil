/** The keyboard half of an open listbox popup. */
export interface ListboxKeys {
  /** Starts hearing the keys; `first` is marked active at once. */
  arm(first?: HTMLElement | null): void;
  /** Stops hearing them and clears the active row and aria-activedescendant. */
  disarm(): void;
  active(): HTMLElement | null;
}
/** Arrow/Home/End move the active row of `rows()`, Enter hands it to `pick`; `focusEl()` carries aria-activedescendant. */
export declare const listboxKeys: (opts: {
  rows: () => HTMLElement[];
  focusEl: () => HTMLElement | null;
  pick: (row: HTMLElement) => void;
  /** The committed row the first arrow lands on. */
  current?: () => HTMLElement | null;
}) => ListboxKeys;
