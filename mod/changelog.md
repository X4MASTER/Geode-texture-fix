# Changelog

## v1.2.7
- **Added** more temporary on-screen messages to find why official level replays fail

## v1.2.5
- **Fixed** replays of the official levels not starting. The button now uses the level page's own start step, which also loads the level data

## v1.2.6
- **Added** temporary on-screen messages to find why official level replays fail

## v1.2.6
- **Added** temporary on-screen messages to find why official level replays fail

## v1.2.5
- **Fixed** replays of the official levels not starting. The button now uses the level page's own start step, which also loads the level data

## v1.2.4
- **Fixed** main-level replays opening through the game's normal level-launch path so official level data is initialized

## v1.2.3
- **Fixed** main-level replays opening through the game's normal level-launch path so official level data is initialized
- **Fixed** replay buttons on the main levels responding to taps

## v1.2.2
- **Fixed** replay loading and saving failures now show an error notification
- **Fixed** a replay request starting on the wrong level if its original launch failed
- **Fixed** the debug overlay showing P2 labels for P1 inputs

## v1.2.1
- **Added** tags to the mod
- **Changed** removed the web link that opened the same GitHub page as the GitHub button

## v1.2.0
- **Fixed** replays of the official levels not starting. The replay button now opens the level itself
- **Fixed** platformer levels. Platformers use checkpoints, so every death and respawn is now part of the replay and it plays back exactly like your run
- **Fixed** the replay button showing on the "Coming Soon!" page, which isn't a level
- **Fixed** the replay button covering the coins on the official level cards. It's now to the right of the card
- **Changed** the </> button on the pause menu is now a picture instead of text, centered, and the same size as the buttons next to it
- **Added** replay buttons in the Tower, next to each door's info button
- **Changed** a replay that fails to start can no longer turn your next normal play into a replay

## v1.1.2
- **Fixed** the </> button being drawn as a gray square. It's now a round button, gray when off and green when on
- **Fixed** the </> button overlapping another button in the top right corner. It now joins the column of round buttons on the right of the pause menu

## v1.1.1
- **Fixed** a crash when opening the pause menu while a replay is playing

## v1.1.0
- **Added** a </> button to the pause menu while a replay is playing. It turns the debug overlay on and off
- **Added** the debug overlay: the replay's name, level ID, save date, game version, length, clicks and average clicks per second, plus live numbers (step, time, clicks so far, next input, held buttons)
- **Added** a setting to only replace a replay when the new run is faster
- **Added** more information inside new replays: level name, game version, save date and length. Old replays still work
- **Added** the number of clicks and the length to the "Replay saved" message
- **Fixed** a replay that goes out of sync repeating forever. It now stops with a message
- **Fixed** the first attempt of a level not being recorded in some cases
- **Fixed** leaving a level in the middle of the game's update when a replay ends
- **Changed** the code is split into smaller files, and the replay file format has automatic tests

## v1.0.1
- **Fixed** the replay button showing a broken purple and black square instead of its icon
- **Changed** the replay button is now in the column of round buttons on the left of the level page, so it no longer covers the stats
- **Added** replays for the official levels. The button is next to the level card on the main levels screen

## v1.0.0
- First release
- **Added** replays that are saved when you beat a level
- **Added** a replay button on the level page. It's gray if the level has no replay
- **Added** settings to turn saving off, and to keep your first replay instead of replacing it
