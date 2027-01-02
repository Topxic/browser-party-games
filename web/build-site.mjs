// Puts the site together from the web build: a start page and one folder per game.
// Usage: node web/build-site.mjs   (after building the web-release preset; writes build/site)
import { execFileSync } from 'node:child_process';
import { cp, mkdir, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { existsSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const from = join(root, 'build', 'web-release');
const to = join(root, 'build', 'site');
const git = (...args) => execFileSync('git', ['-C', root, ...args], { encoding: 'utf8' }).trim();
const escape = (text) => text.replace(/[&<>"]/g, (c) => `&#${c.charCodeAt(0)};`);

await rm(to, { recursive: true, force: true });
await mkdir(to, { recursive: true });

const names = (await readdir(join(root, 'games'))).filter((name) => existsSync(join(root, 'games', name, 'main.cpp')));
const links = [];
for (const name of names.sort()) {
  const { title, description } = JSON.parse(await readFile(join(root, 'games', name, 'game.json'), 'utf8'));
  await mkdir(join(to, name));
  await cp(join(from, `${name}.html`), join(to, name, 'index.html'));
  // A game without shaders has no .data.
  for (const type of ['js', 'wasm', 'data'].filter((type) => existsSync(join(from, `${name}.${type}`)))) await cp(join(from, `${name}.${type}`), join(to, name, `${name}.${type}`));
  links.push(`<a class="game" href="${name}/"><strong>${escape(title)}</strong>${escape(description)}</a>`);
}

const commit = process.env.GITHUB_SHA ?? git('rev-parse', 'HEAD');
const branch = process.env.GITHUB_REF_NAME ?? git('branch', '--show-current');
const build = `Built from <a href="https://github.com/Topxic/browser-party-games/commit/${commit}">${escape(branch)} at ${commit.slice(0, 7)}</a>`;
const page = await readFile(join(root, 'web', 'index.html'), 'utf8');
await writeFile(join(to, 'index.html'), page
  .replace('<!-- games -->', () => links.join('\n  '))
  .replace('<!-- build -->', () => build));
await cp(join(root, 'web', '_headers'), join(to, '_headers'));
console.log(`build/site: ${names.join(', ')}`);
