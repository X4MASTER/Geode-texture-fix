#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include "session.hpp"

using namespace geode::prelude;

// Recording and playing back clicks. Inputs are stored by physics step, so a replay starts
// exactly like the attempt it was recorded from and presses the same buttons on the same steps.
class $modify(ReplayBaseLayer, GJBaseGameLayer) {
	// Presses (or releases) every recorded button that belongs to the current step
	void pressDueInputs() {
		auto& s = replays::session();
		auto const& inputs = s.replay.inputs;

		while (s.next < inputs.size() && inputs[s.next].frame <= s.frame) {
			auto const& input = inputs[s.next++];

			if (input.down) {
				s.held |= replays::heldBit(input.player1, input.button);
				s.pressesPlayed++;
			} else {
				s.held &= ~replays::heldBit(input.player1, input.button);
			}

			s.injecting = true;
			this->handleButton(input.down, input.button, input.player1);
			s.injecting = false;
		}
	}

	void processCommands(float dt, bool isHalfTick, bool isLastTick) {
		// Only inside a level (not the editor)
		if (!PlayLayer::get()) {
			GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
			return;
		}

		auto& s = replays::session();
		if (s.playing) this->pressDueInputs();

		GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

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
				if (s.recorded.size() >= replays::MAX_REPLAY_INPUTS) {
					s.recordingOverflowed = true;
				} else {
					replays::Input input;
					input.frame = s.frame;
					input.down = down;
					input.player1 = isPlayer1;
					input.button = static_cast<uint8_t>(button);
					s.recorded.push_back(input);
				}
			}
		}

		GJBaseGameLayer::handleButton(down, button, isPlayer1);
	}
};
