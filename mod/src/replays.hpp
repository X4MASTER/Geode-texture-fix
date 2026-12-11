#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <optional>
#include <vector>

// Saving, loading and the state shared between the hooks.
namespace replays {
	using namespace geode::prelude;

	// One press or release of a button
	struct Input {
		uint32_t frame = 0;     // physics step since the attempt started
		bool down = false;      // pressed (true) or released (false)
		bool player1 = true;    // player 1 or player 2
		uint8_t button = 1;     // 1 = jump, 2 and 3 = left and right (platformer)
	};

	struct Replay {
		uint32_t levelVersion = 0;
		std::vector<Input> inputs;
	};

	// Replay of the run that beat this level. Empty if there is none, or the level was updated since.
	std::optional<Replay> load(GJGameLevel* level);
	bool save(GJGameLevel* level, Replay const& replay);
	bool exists(GJGameLevel* level);

	// State shared by the level page and the hooks inside a level
	struct Session {
		// Watching a replay
		Replay replay;
		bool pending = false;           // a replay was started from the level page
		bool startedFromButton = false; // the play button is being pressed by our replay button
		bool playing = false;           // a replay is running in the current level
		bool injecting = false;         // we are pressing a button ourselves
		size_t next = 0;                // next input to press

		// Recording
		bool recording = false;
		std::vector<Input> recorded;

		uint32_t frame = 0;             // physics steps since the attempt started
	};
	Session& session();

	inline bool enabled(char const* setting) {
		return Mod::get()->getSettingValue<bool>(setting);
	}
}
