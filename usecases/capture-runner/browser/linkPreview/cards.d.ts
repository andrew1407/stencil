export type CardInput = { link: string; tags: Record<string, string>; image: string };
export type CardLook = (input: CardInput) => string;
export const CARD: Readonly<{ light: CardLook; dark: CardLook }>;
