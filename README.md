# Browser party games

Party games for phones and desktops that run in the browser, written in C++ on
[plr-engine](https://github.com/Topxic/plr-engine) and compiled to WebAssembly. They draw with
WebGPU, or with WebGL 2 where there is none.

- `race`: build a creature from bones and muscles, train a small network to run and to jump with it,
  and race it over a course with gaps against the computer's creatures. A tap makes it jump. Coins
  pay for body parts and training. One player so far; several players are the plan.
- `hello`: a placeholder that shows that the build and the deploy work.

## From a change to a page

Every push to any branch runs `.github/workflows/ci.yml`:

1. It builds the games for the desktop and runs the tests of their rules, shaders and pictures.
2. It builds them for the browser and opens each one in headless Chromium, on WebGPU and WebGL 2,
   at desktop and phone size.
3. If all of that passes, it deploys the site to the Cloudflare Pages project `browser-party-games`.
   `main` goes to <https://browser-party-games.pages.dev> and every other branch to a preview address
   of its own, `https://<branch>.browser-party-games.pages.dev`. The address is in the summary of the
   run and on the pull request.

Previews are public to anyone with the address.

### Setup, once

The deploy needs two secrets, in the repository under Settings > Secrets and variables > Actions:

- `CLOUDFLARE_API_TOKEN`: a Cloudflare API token with the permission *Account, Cloudflare Pages, Edit*
- `CLOUDFLARE_ACCOUNT_ID`: the ID of the Cloudflare account

Without them the games are built and tested, but not deployed. The first deploy creates the Pages
project.

## Build and test on your own machine

```
scripts/setup.sh     # once; installs the tools (Ubuntu)
scripts/check.sh     # builds and tests everything like CI
python3 -m http.server -d build/site     # then open http://localhost:8000
```

`build/desktop-release/hello` is the same game in a desktop window. It reloads a shader when you
save it.

## A game

A game is a folder in `games/`. The build, the tests and the start page find it on their own.

| File | |
| --- | --- |
| `main.cpp` | Connects the rules to the screen and the input (`plr::platform::App`). `GAME_DIR` is the game's folder, on the desktop and in the browser. |
| `Game.h` | The rules, without drawing or input, so that they can be tested, and run on a server in a multiplayer game. |
| `tests.cpp` | Tests of the rules ([doctest](https://github.com/doctest/doctest)). Optional. |
| `shaders/` | GLSL 450. Optional. Every shader is checked for all three graphics APIs. |
| `extra.cmake` | More targets that only this game needs. Optional. |
| `game.json` | Title and description for the start page. |

`tests/golden/<game>.png` is the picture the game shows after 60 frames. To create or update it, run
`PLR_UPDATE_GOLDEN=1 scripts/check.sh` and look at the result before you commit it.

Games can use [Box2D](https://box2d.org) for 2D physics.

In `race`, training gives the same result on every machine, natively and in the browser. After a change
of its physics, network, training or rivals, run `build/desktop-release/race_rivals games/race/Rivals.h`,
which trains the computer's creatures again, and put the new number into the test that fails.

The engine is pinned by `PLR_ENGINE_COMMIT` in `CMakeLists.txt`.
