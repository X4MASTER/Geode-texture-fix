#pragma once

// How a replay is played back, including platformer respawns and the position check.
// Standard library only (no game code), so it can be tested on its own (see tests/).

#include <cstddef>
#include <cstdint>
#include <functional>
#include "replay_format.hpp"

namespace replays {
	// Which bit of Playback::held belongs to this button
	inline uint32_t heldBit(bool player1, uint8_t button) {
		return 1u << ((player1 ? 0 : 4) + (button & 3));
	}

	// Presses or releases a button in the game
	using InputSink = std::function<void(Input const&)>;

	// How far a replay has got
	struct Playback {
		size_t next = 0;               // index of the next input
		size_t pressesPlayed = 0;
		size_t respawnsPlayed = 0;
		uint32_t held = 0;             // buttons being held: bits 0-3 player 1, bits 4-7 player 2
		size_t nextSample = 0;         // next position sample to compare
		int64_t lastRespawnDrift = 0;  // steps between where the replay respawned and where the recording did
		bool hasRespawned = false;

		// Back to step 0 of the recording
		void restart() { *this = Playback(); }
	};

	// Does one input: keeps the counters and holds in step, then hands it to the game
	void applyInput(Playback& playback, Input const& input, InputSink const& sink);

	// Presses everything that is due at this step. It never goes past a respawn marker: after one,
	// the replay waits until the game really respawns the player.
	void pressDueInputs(Playback& playback, Replay const& replay, uint32_t frame, InputSink const& sink);

	// The game is about to respawn the player at a checkpoint. Presses what was recorded before the
	// respawn, then moves `frame` to the step where the recording respawned. Respawn delays depend on
	// real time, so the two can differ by a few steps; this keeps everything after it in line.
	// Returns false if the recording has no respawn here: the replay is out of sync.
	bool beginRespawn(Playback& playback, Replay const& replay, uint32_t& frame, InputSink const& sink);

	// The game finished the respawn. Presses the buttons the game pressed by itself during it.
	void endRespawn(Playback& playback, Replay const& replay, InputSink const& sink);

	// The recording says the player respawns, but the replay is long past that step without a respawn
	constexpr uint32_t RESPAWN_GRACE_STEPS = 480;
	bool respawnOverdue(Playback const& playback, Replay const& replay, uint32_t frame);

	// ---- Position check ----

	// A replay is out of sync when the player is further than this from where it was recorded
	constexpr float DESYNC_DISTANCE = 0.75f;

	struct SyncState {
		size_t checked = 0;          // positions compared so far
		bool lost = false;           // the replay has gone out of sync
		uint32_t lostFrame = 0;      // step where it was noticed
		float lostDistance = 0;      // how far off the player was then
		float worstDistance = 0;     // the biggest difference seen
	};

	// Compares the player's position with the recording at this step, if the recording has one.
	// Returns true only at the moment sync is first lost.
	bool checkSync(Playback& playback, SyncState& sync, Replay const& replay, uint32_t frame, float x, float y);
}
