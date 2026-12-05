// The drop overlay's injected calls; mountDropZones runs after DROPZONE_FILES, and both close over nothing.
/** The kit and content/pageKit/dropZones.js. */
export declare const DROPZONE_FILES: string[];
export declare const mountDropZones: (accent?: string, editor?: boolean, mode?: 'system' | 'dark' | 'light') => void;
export declare const unmountDropZones: () => void;
