#pragma once

#include <Geode/Geode.hpp>
#include <vector>
#include "replay_format.hpp"

namespace replays {
	// Everything the hooks share while a level is open
	struct Session {
		// ---- Watching a replay
		Replay replay;
		bool pending = false;            // a replay was started from a level page
		bool startedFromButton = false;  // our replay button is pressing the play button
		bool playing = false;            // a replay is running in the current level
		bool injecting = false;          // we are pressing a button ourselves
		size_t next = 0;                 // index of the next input to press
		size_t pressesPlayed = 0;        // presses done so far
		uint32_t held = 0;               // buttons being held: bits 0-3 player 1, bits 4-7 player 2
		bool debug = false;              // show the debug overlay

		// ---- Recording
		bool recording = false;
		std::vector<Input> recorded;

		// Physics steps since the attempt started
		uint32_t frame = 0;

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
