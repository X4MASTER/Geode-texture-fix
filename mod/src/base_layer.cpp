#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include "player_state.hpp"
#include "replay_control.hpp"
#include "session.hpp"

using namespace geode::prelude;

// Recording and playing back clicks. Inputs are stored by physics step, so a replay starts
// exactly like the attempt it was recorded from and presses the same buttons on the same steps.
class $modify(ReplayBaseLayer, GJBaseGameLayer) {
	// While recording: remember where the player is every quarter of a second.
	// While watching: compare with those positions to notice a desync.
	void checkPlayerPosition(PlayLayer* layer) {
		auto& s = replays::session();
		if (s.frame % replays::SAMPLE_INTERVAL != 0) return;

		float x = 0.f;
		float y = 0.f;
		if (!replays::readPlayerPosition(layer, x, y)) return;

		if (s.recording && !s.playing) {
			if (s.recordedSamples.size() < replays::MAX_SAMPLES) s.recordedSamples.push_back({s.frame, x, y});
		} else if (s.playing) {
			if (replays::checkSync(s.play, s.sync, s.replay, s.frame, x, y)) {
				replays::reportDesync(layer, s.frame, s.sync.lostDistance);
			}
		}
	}

	void processCommands(float dt, bool isHalfTick, bool isLastTick) {
		// Only inside a level (not the editor)
		auto layer = PlayLayer::get();
		if (!layer) {
			GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
			return;
		}

		auto& s = replays::session();
		if (s.playing) {
			replays::pressDueInputs(s.play, s.replay, s.frame, replays::makeSink(this));

			// The recording says the player respawns here, but the game never did
			if (!s.sync.lost && replays::respawnOverdue(s.play, s.replay, s.frame)) {
				s.sync.lost = true;
				s.sync.lostFrame = s.frame;
				replays::reportDesync(layer, s.frame, 0.f);
			}
		}

		GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

		this->checkPlayerPosition(layer);

		// Every call counts as one step. Recording and watching see the same calls in the same
		// order, so a button pressed on call N while recording is pressed on call N while watching.
		s.frame++;
	}

	void handleButton(bool down, int button, bool isPlayer1) {
		if (PlayLayer::get()) {
			auto& s = replays::session();

			// While a replay plays, the replay is in control, not the player
			if (s.playing && !s.injecting) return;

			if (s.recording && !s.playing) {
				replays::Input input;
				input.frame = s.frame;
				input.down = down;
				input.player1 = isPlayer1;
				input.button = static_cast<uint8_t>(button);
				s.record(input);
			}
		}

		GJBaseGameLayer::handleButton(down, button, isPlayer1);
	}
};
