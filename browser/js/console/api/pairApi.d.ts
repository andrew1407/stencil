import type { ApiPart } from '../apiPart.js';
import type { PairController } from '../../net/pair/controller.js';
/** The app's one PairController, made on first use. */
export declare const pairingOf: (app: unknown) => PairController;
export declare const createPairApi: (deps: { app: unknown; guard: <T extends object>(o: T) => T }) => ApiPart;
