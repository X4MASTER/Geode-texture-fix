> [!WARNING]
> This mod was made with the help of AI (Claude by Anthropic). Expect bugs and use it at your own risk.

<p align="center"><img src="mod/logo.png" width="128" alt="Level Replays logo"></p>

# Level Replays

A [Geode](https://geode-sdk.org) mod for Geometry Dash. Beat a level and your clicks are saved as a replay. Tap the replay button on the level's page (or next to the level card, for official levels) to watch yourself beat it again. The button is gray if the level has no replay yet.

## Debug mode

While a replay plays, the pause menu has a **</>** button. It turns on an overlay with the replay's name, length, clicks and live numbers.

## Good to know

- Practice mode and testing don't save replays.
- A replay stops working if the level is updated.
- A replay can go wrong if the game runs differently from when you recorded it (game update, different TPS).

## Links

- [Discord server](https://discord.gg/88MY4XtsWg)
- [Report a bug](https://github.com/X4MASTER/Geode-texture-fix/issues)

## Tests

The replay file format is plain C++ and has its own tests in `tests/`. They run automatically before every build:

```
g++ -std=c++20 -Wall -Wextra -Werror -I mod/src tests/format_test.cpp mod/src/replay_format.cpp mod/src/playback.cpp -o format_test && ./format_test
```

## Building

Every push to `main` builds the mod with GitHub Actions and publishes a release with the `.geode` file.
