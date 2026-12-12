#pragma once

#include <Geode/Geode.hpp>
#include <chrono>
#include <vector>
#include "replay_format.hpp"

namespace replays {
	// Everything the hooks share while a level is open
	struct Session {
		// ---- Watching a replay
		Replay replay;
		bool armed = false;              // a replay was started from a menu, and the level is about to open
		std::chrono::steady_clock::time_point armedAt;
		bool playing = false;            // a replay is running in the current level
		bool injecting = false;          // we are pressing a button ourselves
		size_t next = 0;                 // index of the next input to press
		size_t pressesPlayed = 0;        // presses done so far
		uint32_t held = 0;               // buttons being held: bits 0-3 player 1, bits 4-7 player 2
		bool debug = false;              // show the debug overlay

		// ---- Recording
		bool recording = false;
		bool restartFromStart = false;   // the next reset is a full restart, not a checkpoint respawn
		std::vector<Input> recorded;

		// Physics steps since the attempt started
		uint32_t frame = 0;

		// Called by the menu buttons right before they open the level
		void arm() {
			armed = true;
			armedAt = std::chrono::steady_clock::now();
		}

		// Asked by the level when it opens. True only if a menu started a replay a moment ago,
		// so a replay that failed to start can't hijack a normal play later.
		bool takeArmed() {
			constexpr auto window = std::chrono::seconds(10);
			bool valid = armed && std::chrono::steady_clock::now() - armedAt < window;
			armed = false;
			return valid;
		}

		// Called at the start of every attempt
		void beginAttempt() {
			frame = 0;
			next = 0;
			pressesPlayed = 0;
			held = 0;
			injecting = false;
			recorded.clear();
		}
	};

	Session& session();

	// Is the setting with this key turned on?
	bool enabled(char const* setting);

	// Which bit of Session::held belongs to this button
	inline uint32_t heldBit(bool player1, uint8_t button) {
		return 1u << ((player1 ? 0 : 4) + (button & 3));
	}
}
