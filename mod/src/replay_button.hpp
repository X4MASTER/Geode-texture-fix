#pragma once

#include "replay_store.hpp"
#include "session.hpp"
#include <functional>

namespace replays {
	// The round replay button. It is gray if the level has no replay, and tapping it then
	// explains why. `play` must start the level the normal way: the replay is started through it.
	CCMenuItemSpriteExtra* createButton(GJGameLevel* level, std::function<void()> play, float size);
}
