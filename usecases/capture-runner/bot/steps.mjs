// The chat shots under usecases/docs/bot/img, in the order they are taken: the menus, the edits,
// the pen, the files a chat can send, and — only when the bot has a model behind it — the
// assistant. Each scenario that needs a clean picture sends the cat again first.

const PROGRESS = Object.freeze({ script: /Running your script/, plan: /Working on your request/ });

export function makeBotSteps({ config, runner, chat, picture, samples, withModel, waits }) {
  const shot = (name, keep) => chat.shot(runner, name, keep);
  const freshPhoto = () => chat.upload(picture);
  const skipped = (name) => console.log(`  ${name} skipped: run with --with-model when the bot has one`);

  return Object.freeze([
    { name: 'start-menu', run: async (ctx) => {
      if (!ctx.started) await chat.send('/start');
      await shot('start-menu');
    } },
    { name: 'photo-edit-menu', run: async () => { await freshPhoto(); await shot('photo-edit-menu', 1); } },
    { name: 'crop', run: async () => { await chat.send('/crop x1=10% x2=90% y1=10% y2=90%'); await shot('crop'); } },
    { name: 'filter', run: async () => {
      await chat.tap('Filter', 'Sepia');
      await shot('filter-menu', 1);
      await chat.tap('B&W');
      await shot('filter-bw', 1);
    } },
    { name: 'draw-rect', run: async () => { await chat.send('/draw rect 29%,41% 71%,70%'); await shot('draw-rect'); } },
    // The keyboards behind the edit keyboard's buttons; each one edits the newest message in place.
    { name: 'menus', run: async () => {
      for (const [name, button, reveals] of [['menu-edit', 'Edit', 'Crop'], ['menu-draw', 'Draw', 'Undo line'],
        ['menu-download', 'Download', 'Project']]) {
        await chat.tap(button, reveals);
        await shot(name, 1);
        await chat.tap('Back', 'Filter');
      }
    } },
    { name: 'pen', run: async () => {
      for (const line of ['/color #facc15', '/thickness 5', '/style dashed']) await chat.send(line);
      // The left ear, in the cropped picture's percentages (the crop step keeps 10–90%).
      await chat.send('/draw line 27%,34% 31%,1% 42%,20%');
      await shot('pen', 8);
    } },
    { name: 'undo', run: async () => { await chat.tap('Undo'); await shot('undo', 1); } },
    { name: 'rename-describe', run: async () => {
      await chat.tap('Rename');
      await chat.send(config.get('names.project'));
      await chat.tap('Describe');
      await chat.send(config.get('names.description'));
      await shot('rename-describe', 6);
    } },
    { name: 'status', run: async () => { await chat.send('/status'); await shot('status'); } },
    // A bare /pagefit answers the current fit with its option buttons; each tap is answered anew, and a
    // place mode's answer adds the anchor grid. Nothing in the picture changes, so no fresh photo.
    { name: 'pagefit', run: async () => {
      await chat.send('/pagefit');
      await chat.tap('Place landscape');
      await chat.tap('Bottom center');
      await shot('pagefit', 4);
    } },
    { name: 'script', run: async () => {
      await freshPhoto();
      await chat.send('/script @crop 10% ; @filter sepia ; @use line #4ade80 5px dashed ; @line (154,292) (220,427) (384,472) (548,427) (614,292)',
        { expect: 2, notice: PROGRESS.script, timeout: waits.promptMs });   // late in a run, 40 s is not always enough
      await shot('script', 4);
    } },
    // The files a chat can send: a script, a layout, a project and a video.
    { name: 'upload-script', run: async () => {
      await freshPhoto();
      await chat.upload(samples.script, { kind: 'file', expect: 2, notice: PROGRESS.script, timeout: waits.promptMs });
      await shot('upload-script', 3);
    } },
    { name: 'upload-layout', run: async () => {
      await freshPhoto();
      await chat.upload(samples.layout, { kind: 'file' });
      await shot('upload-layout', 2);
    } },
    { name: 'upload-project', run: async () => {
      await chat.upload(samples.project, { kind: 'file' });
      await shot('upload-project', 2);
    } },
    { name: 'video-frame', run: async () => {
      await chat.upload(samples.video, { expect: 2 });
      await chat.send('/frame 30');
      await shot('video-frame', 5);
    } },
    { name: 'blank', run: async () => { await chat.send('/blank b5 black'); await shot('blank'); } },
    { name: 'help', run: async () => { await chat.send('/help'); await shot('help'); } },
    // Chat mode needs no model to switch on; a turn in it does.
    { name: 'chat', run: async () => {
      await freshPhoto();
      await chat.tap('Chat');
      await shot('chat-mode', 1);
      if (withModel) {
        await chat.send(config.prompt('botChat'), { expect: 2, notice: PROGRESS.plan, timeout: waits.promptMs });
        await shot('chat-turn', 3);
      } else skipped('chat-turn');
      // Typed, not tapped: a turn's photo carries a newer keyboard than the chat-mode one.
      await chat.send('/chat off');
    } },
    { name: 'prompt', run: async () => {
      if (!withModel) return skipped('prompt');
      await freshPhoto();
      await chat.send(`/prompt ${config.prompt('real')}`, { expect: 2, notice: PROGRESS.plan, timeout: waits.promptMs });
      await shot('prompt', 3);
    } },
  ]);
}
