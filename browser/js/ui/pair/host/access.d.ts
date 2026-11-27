// The Viewer / Editor select a host shows for each guest.
/** The select's tip: what Viewer and Editor each allow. */
export declare const ACCESS_TIP: string;
/** The select's markup at `access`; `attr` names whose choice it is, `name` the guest. */
export declare const accessSelect: (access: 'edit' | 'view', attr: string, name?: string) => string;
/** Turns every access select under `root` into the app's custom select. */
export declare const enhanceAccess: (root: ParentNode) => void;
