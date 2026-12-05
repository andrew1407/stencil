// The soft asks read each statement's own command word: a word in a grep pattern, a commit message or after an unrelated
// tool never asks, while the real command still does — wrapped, grouped or handed to a shell. Run: node --test …/bash/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { decide } from '../../guard.mjs';
import { ctx } from '../testCtx.mjs';

const bash = (command) => decide({ tool_name: 'Bash', tool_input: { command } }, ctx).decision;

test('everyday commands that mention a risky word pass', () => {
  for (const c of ['cd browser && npm test && git add -A', 'dotnet test X.slnx && git add bot', 'grep -rn "sudo" docs/',
    'grep -rn systemctl server/', 'rg "npm install" README.md', 'echo "git push" > notes.txt', 'npm install', 'npm ci',
    'git commit -m "drop sudo and git push from docs"', 'npx playwright install chromium', 'git stash && git stash pop']) {
    assert.equal(bash(c), 'allow', c);
  }
});

test('the real command still asks, however it is wrapped', () => {
  for (const c of ['sudo make install', 'npm install lodash', 'npm i -D vitest', 'pip install requests', 'cargo add serde',
    'go install golang.org/x/tools/gopls@latest', 'dotnet add package Foo', 'git push', 'FOO=1 git push origin main',
    'git -C repo push --force', '(cd x && git push)', 'bash -c "git push"', 'echo $(git push)', 'nice -n 10 git reset --hard',
    'git clean -fd', 'git checkout -- a.js', 'git branch -D old', 'git stash drop', 'docker compose down -v',
    'docker volume rm pg', 'launchctl load x.plist', 'cli/zig-out/bin/stencil --remote-update -i a.png']) {
    assert.equal(bash(c), 'ask', c);
  }
});
