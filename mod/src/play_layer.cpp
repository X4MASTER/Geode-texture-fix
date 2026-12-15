#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <ctime>
#include "debug_overlay.hpp"
#include "replay_store.hpp"
#include "session.hpp"

using namespace geode::prelude;

namespace {
	// A death this far into a replay means it went out of sync (the first steps of an attempt
	// are not counted, because the level resets itself while it starts)
	constexpr uint32_t DESYNC_MIN_STEPS = 60;

	// Platformer levels have checkpoints in normal mode. The names differ between versions.
	template <class Layer>
	bool isPlatformer(Layer* layer) {
		if constexpr (requires { layer->m_isPlatformer; }) return layer->m_isPlatformer;
		else if constexpr (requires { layer->m_level->isPlatformer(); }) return layer->m_level->isPlatformer();
		else return false;
	}

	// How many checkpoints the player has placed. -1 if the game version doesn't tell us.
	template <class Layer>
	int checkpointCount(Layer* layer) {
		if constexpr (requires { layer->m_checkpointArray->count(); }) {
			return layer->m_checkpointArray ? static_cast<int>(layer->m_checkpointArray->count()) : 0;
		} else {
			return -1;
		}
	}

	bool shouldRecord(PlayLayer* layer) {
		return !replays::session().playing
			&& replays::enabled("save-replays")
			&& !layer->m_isPracticeMode
			&& !layer->m_isTestMode;
	}

	// Leaving the level in the middle of the game's own update could break things,
	// so it is done a moment later.
	void quitLater(PlayLayer* layer) {
		Ref<PlayLayer> keep = layer;
		queueInMainThread([keep]() { keep->onQuit(); });
	}

	void endReplay(PlayLayer* layer, char const* message, NotificationIcon icon) {
		auto& s = replays::session();
		s.playing = false;
		s.resetPlaybackSpeed();
		Notification::create(message, icon)->show();
		quitLater(layer);
	}

	// Keep the clicks of the run that just beat the level
	void saveRun(PlayLayer* layer) {
		auto& s = replays::session();
		auto level = layer->m_level;
		if (s.recordingOverflowed) {
			Notification::create("Replay not saved: this run exceeded the input limit", NotificationIcon::Error)->show();
			return;
		}

		replays::Replay run;
		run.levelID = level->m_levelID.value();
		run.levelType = static_cast<int32_t>(level->m_levelType);
		run.levelVersion = static_cast<uint32_t>(level->m_levelVersion);
		run.levelName = level->m_levelName.c_str();
		run.gameVersion = Loader::get()->getGameVersion();
		run.savedAt = static_cast<uint64_t>(std::time(nullptr));
		run.totalSteps = s.frame;
		run.inputs = s.recorded;

		auto previous = replays::load(level);
		if (previous) {
			if (!replays::enabled("overwrite-replays")) {
				Notification::create("Replay not replaced: keeping the saved run", NotificationIcon::Info)->show();
				return;
			}
			bool notFaster = previous->totalSteps > 0 && run.totalSteps >= previous->totalSteps;
			if (replays::enabled("only-keep-faster") && notFaster) {
				Notification::create("Replay not replaced: the saved run is faster", NotificationIcon::Info)->show();
				return;
			}
		}

		if (replays::save(level, run)) {
			std::string message;
			if (previous && previous->totalSteps > 0) {
				auto clickDelta = static_cast<long long>(run.pressCount())
					- static_cast<long long>(previous->pressCount());
				message = replays::strf(
					"Replay saved: %s, %zu clicks (%+.1fs, %+lld clicks)",
					replays::formatDuration(run.seconds()).c_str(), run.pressCount(),
					run.seconds() - previous->seconds(), clickDelta
				);
			} else {
				message = replays::strf("Replay saved: %zu clicks, %s",
					run.pressCount(), replays::formatDuration(run.seconds()).c_str());
			}
			Notification::create(
				message,
				NotificationIcon::Success
			)->show();
		} else {
			Notification::create("Failed to save replay", NotificationIcon::Error)->show();
		}
	}
}

class $modify(ReplayPlayLayer, PlayLayer) {
	bool init(GJGameLevel* level, bool dontCreateObjects) {
		auto& s = replays::session();

		// A menu started a replay a moment ago: this level is the one to watch
		s.playing = s.takeArmed(level);
		s.beginAttempt();

		if (!PlayLayer::init(level, dontCreateObjects)) {
			s.playing = false;
			s.recording = false;
			return false;
		}

		s.recording = shouldRecord(this);
		if (s.playing) {
			s.resetPlaybackSpeed();
			if (s.debug) replays::overlay::show(this);
		}
		return true;
	}

	void resetLevel() {
		auto& s = replays::session();
		bool platformer = isPlatformer(this);

		// With no checkpoints, a respawn goes back to the very start of the level. That is also
		// what the restart button does, so either way it is a fresh attempt.
		bool fullRestart = checkpointCount(this) == 0;

		// Dying during a replay means it went out of sync: stop instead of trying again.
		// (Platformer levels respawn at checkpoints, so dying is normal there.)
		if (s.playing && !platformer && s.frame > DESYNC_MIN_STEPS) {
			endReplay(this, "Replay stopped: it went out of sync", NotificationIcon::Error);
			return;
		}

		PlayLayer::resetLevel();

		// A normal level starts over from step 0 after every death. A platformer respawns at a
		// checkpoint instead, so its clicks and steps keep adding up from the start of the level:
		// a replay then repeats every death and respawn exactly as they happened.
		if (!platformer || fullRestart) {
			s.beginAttempt();
		} else if (s.playing) {
			// Checkpoint respawns clear the game's pressed-button state. Restore buttons that
			// were held at death so the replay continues with the same platformer controls.
			for (bool player1 : {true, false}) {
				for (uint8_t button = 1; button <= 3; button++) {
					if ((s.held & replays::heldBit(player1, button)) == 0) continue;
					s.injecting = true;
					this->handleButton(true, button, player1);
					s.injecting = false;
				}
			}
		}
		s.recording = shouldRecord(this);
	}

	void levelComplete() {
		auto& s = replays::session();

		// Watching a replay: don't count it as a new completion, just go back
		if (s.playing) {
			endReplay(this, "Replay finished", NotificationIcon::Success);
			return;
		}

		// Beat the level for real
		if (s.recording && !m_isPracticeMode && !m_isTestMode) {
			s.recording = false; // only once, even if the game calls this again
			saveRun(this);
		}

		PlayLayer::levelComplete();
	}

	void onQuit() {
		auto& s = replays::session();
		if (s.playing) s.resetPlaybackSpeed();
		s.playing = false;
		PlayLayer::onQuit();
	}
};
