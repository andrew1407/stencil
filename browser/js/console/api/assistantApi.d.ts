import type { ApiPart, ConsoleUi } from '../apiPart.js';
export declare const createAssistantApi: (deps: {
  app: unknown;
  guard: <T extends object>(obj: T) => T;
  ui?: Partial<ConsoleUi>;
}) => ApiPart;
