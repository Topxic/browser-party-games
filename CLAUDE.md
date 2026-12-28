# Working in this repository

README.md explains the pipeline and what a game folder contains. Lorenz develops the games by
chat: they describe a change, you make it, and they play it at the branch's preview address.

- Run `scripts/setup.sh` once in a fresh container, then `scripts/check.sh` before every push. It
  does what CI does. Needs network access to center2.conan.io.
- Work on a branch and push it; CI deploys it. Give Lorenz the preview address, not only the pull
  request. Merging to `main` publishes, so leave that to them.
- After a visual change, look at `build/launch-test/*.png` (desktop and phone, both backends).
- Phones come first: everything must work with a tap. In a game that draws to the window, a tap
  arrives as a click of the left mouse button.
- Keep a game's rules in `Game.h`, free of drawing, input and clocks (pass `dt` in). The aim is
  multiplayer, and only such rules can run on a server or be replayed.
- WebGL 2 has no compute shaders. Either do without them or give the game a second way
  (plr-engine's README, "Writing shaders that work on both backends").
- Engine changes belong in Topxic/plr-engine. Try them here with
  `cmake --preset desktop-release -DPLR_ENGINE_DIR=...`, then raise `PLR_ENGINE_COMMIT`.
