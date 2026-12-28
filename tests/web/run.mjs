// Opens every game of the finished site in headless Chromium, on WebGPU and on WebGL 2, at desktop
// and phone size. Fails if a game does not start, reports an error or draws only one colour.
// Usage: node run.mjs [game...]   (needs build/site, see scripts/check.sh)
// Writes what each game showed to build/launch-test/<game>-<backend>-<screen>.png.
import { createServer } from 'node:http';
import { mkdir, readFile, readdir } from 'node:fs/promises';
import { createRequire } from 'node:module';
import { extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';

// require also finds a Playwright that is installed globally, as in Claude's cloud environment.
const { chromium } = createRequire(import.meta.url)('playwright');

const build = fileURLToPath(new URL('../../build/', import.meta.url));
const site = join(build, 'site');
const shots = join(build, 'launch-test');
const all = (await readdir(site, { withFileTypes: true })).filter((entry) => entry.isDirectory()).map((entry) => entry.name);
const games = process.argv.length > 2 ? process.argv.slice(2) : all;

const TIMEOUT = 60_000;
const SCREENS = {
  desktop: { viewport: { width: 900, height: 510 } },
  phone: { viewport: { width: 270, height: 480 }, isMobile: true, hasTouch: true },
};
const BACKENDS = { webgpu: '', webgl2: '?backend=webgl2' };

const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };
const server = createServer(async (req, res) => {
  let path = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname));
  if (path.endsWith('/')) path += 'index.html';
  try {
    const body = await readFile(join(site, path));
    res.writeHead(200, { 'Content-Type': types[extname(path)] ?? 'application/octet-stream' });
    res.end(body);
  } catch {
    res.writeHead(404).end();
  }
});
await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
const origin = `http://127.0.0.1:${server.address().port}`;

// Software WebGPU. Without the Vulkan flags the device is lost on the first frame.
const browser = await chromium.launch({
  args: [
    '--enable-unsafe-webgpu',
    '--use-webgpu-adapter=swiftshader',
    '--enable-features=Vulkan',
    '--use-vulkan=swiftshader',
    '--use-angle=swiftshader',
  ],
});

/** How many different colours a PNG has; runs in a page. */
async function countColours(png) {
  const image = await createImageBitmap(await (await fetch(`data:image/png;base64,${png}`)).blob());
  const context = new OffscreenCanvas(image.width, image.height).getContext('2d');
  context.drawImage(image, 0, 0);
  return new Set(new Uint32Array(context.getImageData(0, 0, image.width, image.height).data.buffer)).size;
}

async function launch(game, backend, screen) {
  const context = await browser.newContext(SCREENS[screen]);
  const page = await context.newPage();
  const problems = [];
  let webgl = false;
  page.on('pageerror', (e) => problems.push(e.message));
  page.on('console', (m) => {
    webgl ||= m.text().includes('WebGL 2');
    if (m.type() === 'error' || m.text().includes('GL_INVALID')) problems.push(m.text());
  });
  try {
    await page.goto(`${origin}/${game}/${BACKENDS[backend]}`);
    // `state` belongs to the engine's page (plr-engine, web/README.md): 'ready' after the first frame.
    await page.waitForFunction(() => state !== 'loading', null, { timeout: TIMEOUT });
    const { width, height } = SCREENS[screen].viewport;
    if (screen === 'phone') await page.touchscreen.tap(width / 2, height / 3);
    else await page.mouse.click(width / 2, height / 3);
    await page.waitForTimeout(500); // some frames, so that a crash after the first one shows too
    const png = await page.screenshot({ path: join(shots, `${game}-${backend}-${screen}.png`) });
    if ((await page.evaluate(() => state)) !== 'ready') problems.push('the game did not start');
    if ((await page.evaluate(countColours, png.toString('base64'))) < 2) problems.push('the screen is empty');
    if (webgl !== (backend === 'webgl2')) problems.push(`the game did not run on ${backend}`);
  } catch (e) {
    problems.push(e.message);
  } finally {
    await context.close();
  }
  return problems;
}

await mkdir(shots, { recursive: true });
let failed = games.length ? 0 : 1;
for (const game of games)
  for (const backend of Object.keys(BACKENDS))
    for (const screen of Object.keys(SCREENS)) {
      const problems = await launch(game, backend, screen);
      if (problems.length) failed++;
      console.log([`${problems.length ? 'FAIL' : 'ok  '} ${game} on ${backend}, ${screen}`, ...problems].join('\n    '));
    }
await browser.close();
server.close();
process.exit(failed ? 1 : 0);
