#include "playback.hpp"
#include <algorithm>
#include <cmath>

namespace replays {
	void applyInput(Playback& playback, Input const& input, InputSink const& sink) {
		if (!input.isMarker()) {
			if (input.down) {
				playback.held |= heldBit(input.player1, input.button);
				playback.pressesPlayed++;
			} else {
				playback.held &= ~heldBit(input.player1, input.button);
			}
		}
		if (sink) sink(input);
	}

	void pressDueInputs(Playback& playback, Replay const& replay, uint32_t frame, InputSink const& sink) {
		auto const& inputs = replay.inputs;
		while (playback.next < inputs.size()) {
			auto const& input = inputs[playback.next];
			if (input.isMarker()) return;
			if (input.frame > frame) return;

			playback.next++;
			applyInput(playback, input, sink);
		}
	}

	bool beginRespawn(Playback& playback, Replay const& replay, uint32_t& frame, InputSink const& sink) {
		auto const& inputs = replay.inputs;

		// Everything recorded before this respawn (for example presses while the player was dead)
		while (playback.next < inputs.size() && !inputs[playback.next].isMarker()) {
			applyInput(playback, inputs[playback.next], sink);
			playback.next++;
		}

		if (playback.next >= inputs.size() || !inputs[playback.next].isRespawnBegin()) return false;

		uint32_t recordedFrame = inputs[playback.next].frame;
		playback.next++;
		playback.respawnsPlayed++;
		playback.hasRespawned = true;
		playback.lastRespawnDrift = static_cast<int64_t>(frame) - static_cast<int64_t>(recordedFrame);
		frame = recordedFrame;

		// Position checks continue from the recorded respawn step
		auto const& samples = replay.samples;
		playback.nextSample = static_cast<size_t>(std::lower_bound(
			samples.begin(), samples.end(), recordedFrame,
			[](Sample const& sample, uint32_t value) { return sample.frame < value; }
		) - samples.begin());
		return true;
	}

	void endRespawn(Playback& playback, Replay const& replay, InputSink const& sink) {
		auto const& inputs = replay.inputs;
		while (playback.next < inputs.size()) {
			auto const& input = inputs[playback.next];

			if (input.isRespawnEnd()) {
				playback.next++;
				return;
			}
			if (input.isMarker()) return; // a new respawn: not ours to consume

			playback.next++;
			applyInput(playback, input, sink);
		}
	}

	bool respawnOverdue(Playback const& playback, Replay const& replay, uint32_t frame) {
		if (playback.next >= replay.inputs.size()) return false;
		auto const& input = replay.inputs[playback.next];
		return input.isRespawnBegin() && frame > input.frame + RESPAWN_GRACE_STEPS;
	}

	bool checkSync(Playback& playback, SyncState& sync, Replay const& replay, uint32_t frame, float x, float y) {
		auto const& samples = replay.samples;

		// Samples for steps already passed (for example during a death) are skipped
		while (playback.nextSample < samples.size() && samples[playback.nextSample].frame < frame) {
			playback.nextSample++;
		}
		if (playback.nextSample >= samples.size() || samples[playback.nextSample].frame != frame) return false;

		auto const& sample = samples[playback.nextSample++];
		float distance = std::hypot(x - sample.x, y - sample.y);

		sync.checked++;
		sync.worstDistance = std::max(sync.worstDistance, distance);

		if (!sync.lost && distance > DESYNC_DISTANCE) {
			sync.lost = true;
			sync.lostFrame = frame;
			sync.lostDistance = distance;
			return true;
		}
		return false;
	}
}
