#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <ctime>
#include "debug_overlay.hpp"
#include "replay_control.hpp"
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
		run.samples = s.recordedSamples;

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

		// A platformer respawn at a checkpoint keeps the same timeline: steps and clicks keep adding
		// up. (The reset that happens when the level opens, before any step, is never a respawn.)
		bool respawn = platformer && !fullRestart && s.frame > 0;

		if (!respawn) {
			// Dying during a replay means it went out of sync: stop instead of trying again
			if (s.playing && s.frame > DESYNC_MIN_STEPS) {
				replays::endReplay(this, "Replay stopped: it went out of sync", NotificationIcon::Error);
				return;
			}

			// A new attempt starts from step 0. This is set up first, so that buttons the game
			// presses by itself while resetting belong to the new attempt and are recorded.
			s.beginAttempt();
			PlayLayer::resetLevel();
			s.recording = shouldRecord(this);
			return;
		}

		if (s.playing) {
			// The recording says where it respawned. The time between dying and respawning isn't
			// the same in every run, so the step counter is moved to the recorded step: every click
			// after it then lands on the same moment of the level as it did in the recording.
			auto sink = replays::makeSink(this);
			if (!replays::beginRespawn(s.play, s.replay, s.frame, sink)) {
				replays::endReplay(this, "Replay stopped: it went out of sync (an unexpected respawn)", NotificationIcon::Error);
				return;
			}
			log::debug("Level Replays: respawn {} aligned, the replay was {} steps off", s.play.respawnsPlayed, s.play.lastRespawnDrift);

			PlayLayer::resetLevel();

			// Buttons the game pressed itself during the respawn were recorded. They are pressed
			// again here, so the replay needs no guessing about what was held.
			replays::endRespawn(s.play, s.replay, sink);
		} else {
			// Mark the respawn in the recording, with everything the game does during it in between
			if (s.recording) s.record(replays::Input::respawnBegin(s.frame));
			PlayLayer::resetLevel();
			if (s.recording) s.record(replays::Input::respawnEnd(s.frame));
		}

		s.recording = shouldRecord(this);
	}

	void levelComplete() {
		auto& s = replays::session();

		// Watching a replay: don't count it as a new completion, just go back
		if (s.playing) {
			if (s.sync.lost) {
				std::string text = replays::strf("Replay finished (it went out of sync at %s)",
					replays::formatDuration(s.sync.lostFrame / replays::STEPS_PER_SECOND).c_str());
				replays::endReplay(this, text.c_str(), NotificationIcon::Warning);
			} else {
				replays::endReplay(this, "Replay finished", NotificationIcon::Success);
			}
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
