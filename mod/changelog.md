# Changelog

## v2.1.0
- **Fixed** platformer replays going out of sync. Respawns are now part of the recording and the replay lines up with each one, so a different respawn delay no longer shifts every click after it
- **Fixed** buttons the game presses by itself while respawning (a held direction) now being recorded and replayed instead of guessed
- **Added** a position check: replays save where the player is every quarter of a second, and tell you when a replay stops matching, with the time and distance
- **Added** a setting to stop a replay as soon as it goes out of sync
- **Added** respawns and the sync status to the Replay Info panel, and the respawn count to the Replay Library
- **Changed** platformer replays recorded before this version can not line up and should be recorded again

## v2.0.3
- **Changed** the Replay Library is now a proper popup with a title, a scrollable list and Close and Open folder buttons
- **Added** tests for the library list

## v2.0.2
- **Fixed** the game crashing while the mod loads. Two hooks on PlayLayer were removed
- **Changed** replay speed now scales time in the scheduler, only while a replay plays and the game is not paused
- **Changed** the restart button is now detected from the level checkpoints

## v2.0.1
- **Changed** moved the replay library shortcut into the mod settings and removed Tower replay buttons
- **Fixed** replay speed now scales level updates without changing the global scheduler, and the pause-menu speed labels show the exact values
- **Fixed** platformer replays restore held controls after checkpoint respawns
- **Changed** renamed the debug overlay to Replay Info and made its position draggable and persistent

## v2.0.0
- **Changed** removed replay buttons and launch hooks from the official main-level cards; saved/online level replays remain supported
- **Changed** replaced the technical debug panel with a compact replay HUD and removed temporary main-level diagnostics
- **Added** a replay library summary and a shortcut to its storage folder
- **Added** level identity to the replay format so renamed replay files remain playable
- **Added** 0.5x, 1x, 1.5x, and 2x replay playback speeds in the pause menu
- **Added** time and click comparisons when a new replay replaces a saved run
- **Fixed** distinct local-level names that normalize to the same filename no longer overwrite each other's replay
- **Fixed** malformed replay files with unsupported flags, out-of-range frames, or excessive input counts are rejected
- **Fixed** replay recording stops growing past its supported input limit and reports when a run is too large to save

## v1.2.9
- **Added** temporary replay-button release, activation, and callback diagnostics to pinpoint where main-level taps stop

## v1.2.8
- **Added** temporary diagnostics confirming when the main-level replay button is added and pressed, and whether the level opens in replay mode

## v1.2.7
- **Added** a temporary notification when the replay button callback starts the official level launch path

## v1.2.6
- **Added** a temporary notification showing whether the opened level was recognized as a replay

## v1.2.5
- **Changed** official-level replays to use the page's launch step, which loads the built-in level data

## v1.2.4
- **Changed** the official-level replay button to call the level page's normal play handler

## v1.2.3
- **Changed** the main-level replay menu to match the level-selection menu's touch priority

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
