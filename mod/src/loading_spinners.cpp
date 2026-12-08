#include <Geode/modify/CCScheduler.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include "utils.hpp"

using namespace geode::prelude;

namespace {
	// How often to look for stuck spinners (seconds)
	constexpr float SCAN_INTERVAL = 0.5f;

	// One full turn per second
	constexpr float TURN_TIME = 1.f;

	void revive(LoadingSpinner* spinner) {
		spinner->resumeSchedulerAndActions();

		auto circle = spinner->getSpinner();
		if (!circle) return;

		circle->resumeSchedulerAndActions();
		if (circle->numberOfRunningActions() == 0) {
			circle->runAction(CCRepeatForever::create(CCRotateBy::create(TURN_TIME, 360.f)));
		}
	}

	// Hidden nodes are skipped together with everything under them, so only spinners that
	// can actually be seen are visited and the walk stays short.
	void scan(CCNode* node) {
		if (!node || !node->isVisible()) return;

		if (auto spinner = typeinfo_cast<LoadingSpinner*>(node)) {
			revive(spinner);
			return;
		}

		if (auto children = node->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) scan(child);
		}
	}
}

// Geode's rotating loading circles sometimes stop turning (for example after changing tabs
// in the mod browser). Every half second, restart any visible circle that has stopped.
// The hook itself only adds a number per frame; the scan is skipped during levels.
class $modify(SpinnerWatchdog, CCScheduler) {
	void update(float dt) {
		CCScheduler::update(dt);

		auto director = CCDirector::get();
		if (!director || director->getScheduler() != this) return;

		static float elapsed = 0.f;
		elapsed += dt;
		if (elapsed < SCAN_INTERVAL) return;
		elapsed = 0.f;

		if (PlayLayer::get() || LevelEditorLayer::get()) return;
		if (!misc::enabled("fix-loading-spinners")) return;

		scan(director->getRunningScene());
	}
};
