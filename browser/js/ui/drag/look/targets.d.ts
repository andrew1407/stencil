/** Gives `el` its mode's drop look while `on` (brighter `over`), and takes it away when not. */
export declare function lookTarget(el: Element | null, on: boolean, over?: boolean): void;
/** Takes every target's look away: the drag has ended. */
export declare function endTargetLooks(): void;
/** How many targets wear a look now, for the teardown tests. */
export declare function litTargets(): number;
/** How many shards fly round `el` now (0 outside a particle mode), for the cap tests. */
export declare function targetShards(el: Element): number;
