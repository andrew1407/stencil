export interface ClipSpec { seconds: number; fps: number; size: string; name: string }
export const CLIP: Readonly<ClipSpec>;
export function sampleVideo(spec?: ClipSpec): { dir: string; file: string; name: string };
export function samplePicture(name?: string, opts?: { portrait?: boolean }): Promise<{ file: string; width: number; height: number }>;
