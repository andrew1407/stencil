// The host's own editor while it shows a shared project: linked to its responder as a guest's is
// (contracts/pair/pair-contract.md §1), and back to the link it had when the project is unshared
// or the pairing ends. Desktop twin: desktop/src/app/pair/PairController.cpp.
export class EditorLink {
  #app; #session;
  #saved = undefined;   // the link to put back; undefined = this editor was never relinked

  constructor(app, session) {
    this.#app = app;
    this.#session = session;
  }

  // Shared ones go through the responder; any other project keeps the link it has.
  relink(id) {
    const app = this.#app;
    const session = this.#session();
    const store = session?.store;
    if (id == null || !store?.has(String(id))) return;
    if (this.#saved === undefined) this.#saved = app.remoteLink ?? null;
    app.remoteSync?.detach?.();
    app.remoteLink = { address: session.address, remoteId: String(id), version: store.version(String(id)) };
    app.remoteSync?.noteServerImage?.(store.get(String(id)).project);
    app.updateProjectTitle?.();
  }

  // The editor opened another project: its link is its own, so nothing is put back for it.
  opened(id) {
    this.#saved = undefined;
    this.relink(id);
  }

  unlink() {
    const app = this.#app;
    if (this.#saved === undefined) return;
    app.remoteSync?.detach?.();
    app.remoteLink = this.#saved;
    this.#saved = undefined;
    app.updateProjectTitle?.();
  }
}
