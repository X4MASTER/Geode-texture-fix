#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include "replays.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Recording and playing back clicks. Inputs are stored by physics step, so a replay
// starts exactly like the attempt it was recorded from and presses the same buttons
// on the same steps.
// ---------------------------------------------------------------------------

class $modify(ReplayBaseLayer, GJBaseGameLayer) {
	void processCommands(float dt, bool isHalfTick, bool isLastTick) {
		// Only inside a level (not the editor)
		if (!PlayLayer::get()) {
			GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
			return;
		}

		auto& s = replays::session();

		// Press the recorded buttons that belong to this step
		if (s.playing) {
			auto const& inputs = s.replay.inputs;
			while (s.next < inputs.size() && inputs[s.next].frame <= s.frame) {
				auto const& input = inputs[s.next++];
				s.injecting = true;
				this->handleButton(input.down, input.button, input.player1);
				s.injecting = false;
			}
		}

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
				replays::Input input;
				input.frame = s.frame;
				input.down = down;
				input.player1 = isPlayer1;
				input.button = static_cast<uint8_t>(button);
				s.recorded.push_back(input);
			}
		}

		GJBaseGameLayer::handleButton(down, button, isPlayer1);
	}
};

class $modify(ReplayPlayLayer, PlayLayer) {
	bool init(GJGameLevel* level, bool dontCreateObjects) {
		auto& s = replays::session();

		// A replay was started from the level page: this level is the one to watch
		s.playing = s.pending;
		s.pending = false;
		s.injecting = false;
		s.next = 0;
		s.frame = 0;
		s.recorded.clear();

		return PlayLayer::init(level, dontCreateObjects);
	}

	// Every new attempt starts from step 0
	void resetLevel() {
		PlayLayer::resetLevel();

		auto& s = replays::session();
		s.frame = 0;
		s.next = 0;
		s.recorded.clear();
		s.recording = !s.playing
			&& replays::enabled("save-replays")
			&& !m_isPracticeMode
			&& !m_isTestMode;
	}

	void levelComplete() {
		auto& s = replays::session();

		// Watching a replay: don't count it as a new completion, just go back
		if (s.playing) {
			s.playing = false;
			Notification::create("Replay finished", NotificationIcon::Success)->show();
			this->onQuit();
			return;
		}

		// Beat the level for real: keep the clicks of this attempt
		if (s.recording && !m_isPracticeMode && !m_isTestMode) {
			bool keepOld = !replays::enabled("overwrite-replays") && replays::exists(m_level);
			if (!keepOld) {
				replays::Replay replay;
				replay.levelVersion = static_cast<uint32_t>(m_level->m_levelVersion);
				replay.inputs = s.recorded;
				if (replays::save(m_level, replay)) {
					Notification::create("Replay saved", NotificationIcon::Success)->show();
				}
			}
		}

		PlayLayer::levelComplete();
	}

	void onQuit() {
		replays::session().playing = false;
		PlayLayer::onQuit();
	}
};
