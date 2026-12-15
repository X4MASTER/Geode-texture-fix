#include <Geode/modify/CCScheduler.hpp>
#include "session.hpp"

using namespace geode::prelude;

namespace {
	// Is a level on screen, and is the game actually running (not paused)?
	bool gameplayIsRunning() {
		if (!PlayLayer::get()) return false;

		auto director = CCDirector::get();
		auto scene = director ? director->getRunningScene() : nullptr;
		if (!scene) return false;

		// While the pause menu is open the game is stopped, so nothing is sped up or slowed down
		if (auto children = scene->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (typeinfo_cast<PauseLayer*>(child)) return false;
			}
		}
		return true;
	}
}

// Playback speed of a replay: the time the game advances each frame is scaled while a replay is
// being watched. This is done in the scheduler, because hooking PlayLayer's own update function
// crashes the game while the mod loads. Menus are not affected, and neither is the pause menu.
class $modify(ReplaySpeedScheduler, CCScheduler) {
	void update(float dt) {
		auto& s = replays::session();

		if (s.playing) {
			auto director = CCDirector::get();
			if (director && director->getScheduler() == this && gameplayIsRunning()) {
				dt *= s.playbackSpeed();
			}
		}

		CCScheduler::update(dt);
	}
};
