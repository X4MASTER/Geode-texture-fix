#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Notification.hpp>
#include "playback.hpp"

namespace replays {
	// Stops the replay that is playing: shows a message and leaves the level a moment later
	void endReplay(PlayLayer* layer, char const* message, NotificationIcon icon);

	// The way recorded inputs reach the game: presses or releases a button, marked as coming from
	// the replay so it is not blocked like the player's own touches are
	InputSink makeSink(GJBaseGameLayer* layer);

	// The replay no longer matches the recording. Tells the player once, and stops the replay if
	// the "stop on desync" setting is on. `distance` is how far off the player is (0 if unknown).
	void reportDesync(PlayLayer* layer, uint32_t frame, float distance);
}
