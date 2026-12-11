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
		}
	}
}

class $modify(ReplayPlayLayer, PlayLayer) {
	bool init(GJGameLevel* level, bool dontCreateObjects) {
		auto& s = replays::session();

		// A replay was started from a level page: this level is the one to watch
		s.playing = s.pending;
		s.pending = false;
		s.beginAttempt();

		if (!PlayLayer::init(level, dontCreateObjects)) return false;

		s.recording = shouldRecord(this);
		if (s.playing && s.debug) replays::overlay::show(this);
		return true;
	}

	// Every new attempt starts from step 0
	void resetLevel() {
		auto& s = replays::session();

		// Dying during a replay means it went out of sync: stop instead of trying again
		if (s.playing && s.frame > DESYNC_MIN_STEPS) {
			endReplay(this, "Replay stopped: it went out of sync", NotificationIcon::Error);
			return;
		}

		PlayLayer::resetLevel();

		s.beginAttempt();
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
