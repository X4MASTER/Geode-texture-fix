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
		replays::session().playing = false;
		Notification::create(message, icon)->show();
		quitLater(layer);
	}

	// Keep the clicks of the run that just beat the level
	void saveRun(PlayLayer* layer) {
		auto& s = replays::session();
		auto level = layer->m_level;

		replays::Replay run;
		run.levelVersion = static_cast<uint32_t>(level->m_levelVersion);
		run.levelName = level->m_levelName.c_str();
		run.gameVersion = Loader::get()->getGameVersion();
		run.savedAt = static_cast<uint64_t>(std::time(nullptr));
		run.totalSteps = s.frame;
		run.inputs = s.recorded;

		if (auto old = replays::load(level)) {
			if (!replays::enabled("overwrite-replays")) return;
			bool notFaster = old->totalSteps > 0 && run.totalSteps >= old->totalSteps;
			if (replays::enabled("only-keep-faster") && notFaster) return;
		}

		if (replays::save(level, run)) {
			Notification::create(
				replays::strf("Replay saved: %zu clicks, %s", run.pressCount(), replays::formatDuration(run.seconds()).c_str()),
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
		s.restartFromStart = false;
		s.beginAttempt();

		if (!PlayLayer::init(level, dontCreateObjects)) return false;

		s.recording = shouldRecord(this);
		if (s.playing && s.debug) replays::overlay::show(this);
		return true;
	}

	// The "restart" button starts the level over from the very beginning
	void resetLevelFromStart() {
		replays::session().restartFromStart = true;
		PlayLayer::resetLevelFromStart();
	}

	void resetLevel() {
		auto& s = replays::session();
		bool platformer = isPlatformer(this);
		bool fullRestart = s.restartFromStart;
		s.restartFromStart = false;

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
		if (!platformer || fullRestart) s.beginAttempt();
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
		replays::session().playing = false;
		PlayLayer::onQuit();
	}
};
