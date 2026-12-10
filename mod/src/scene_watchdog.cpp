#include <Geode/modify/CCScheduler.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include <algorithm>
#include <vector>
#include "utils.hpp"

using namespace geode::prelude;

namespace {
	// How often to look at the screen (seconds)
	constexpr float SCAN_INTERVAL = 0.25f;

	// A loading circle counts as "on top of" an error message when its center is this close
	// to the message (in points)
	constexpr float OVERLAP_MARGIN = 40.f;

	// One full turn per second
	constexpr float TURN_TIME = 1.f;

	// Everything the fixes care about, collected in a single walk over the screen
	struct Found {
		std::vector<LoadingSpinner*> spinners;      // Geode's loading circles
		std::vector<LoadingCircle*> circles;        // the game's loading circles
		std::vector<CCLabelBMFont*> errorLabels;    // text like "No Internet connection!"
	};

	// Hidden nodes are skipped together with everything under them, and labels are not
	// searched inside, so the walk stays short.
	void scan(CCNode* node, Found& found) {
		if (!node || !node->isVisible()) return;

		if (auto spinner = typeinfo_cast<LoadingSpinner*>(node)) {
			found.spinners.push_back(spinner);
			return;
		}
		if (auto circle = typeinfo_cast<LoadingCircle*>(node)) {
			found.circles.push_back(circle);
			return;
		}
		if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
			if (misc::normalized(label->getString()).find("internet") != std::string::npos) {
				found.errorLabels.push_back(label);
			}
			return;
		}

		if (auto children = node->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) scan(child, found);
		}
	}

	// ---- Fix: Geode's loading circles that stop turning ------------------------------

	void revive(LoadingSpinner* spinner) {
		spinner->resumeSchedulerAndActions();

		auto circle = spinner->getSpinner();
		if (!circle) return;

		circle->resumeSchedulerAndActions();
		if (circle->numberOfRunningActions() == 0) {
			circle->runAction(CCRepeatForever::create(CCRotateBy::create(TURN_TIME, 360.f)));
		}
	}

	// ---- Fix: loading circle spinning on top of an error message ---------------------

	// Bounding box of a node in screen coordinates
	CCRect worldBounds(CCNode* node) {
		CCRect local = node->boundingBox();
		auto parent = node->getParent();
		if (!parent) return local;

		CCPoint a = parent->convertToWorldSpace(local.origin);
		CCPoint b = parent->convertToWorldSpace({local.getMaxX(), local.getMaxY()});
		return CCRect(std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y));
	}

	// Where the circle is drawn, in screen coordinates
	CCPoint worldCenter(CCNode* circle) {
		auto sprite = misc::findNode(circle, [](CCNode* n) { return typeinfo_cast<CCSprite*>(n) != nullptr; });
		auto target = sprite ? sprite : circle;
		auto parent = target->getParent();
		return parent ? parent->convertToWorldSpace(target->getPosition()) : target->getPosition();
	}

	// Circles we hid. Never destroyed on purpose, so nothing is released while the game shuts down.
	std::vector<Ref<LoadingCircle>>& hiddenCircles() {
		static auto* hidden = new std::vector<Ref<LoadingCircle>>();
		return *hidden;
	}

	void showHiddenCircles() {
		auto& hidden = hiddenCircles();
		for (auto& circle : hidden) circle->setVisible(true);
		hidden.clear();
	}

	// Hide any game loading circle that sits on top of an error message. They are shown again
	// once the message is gone (for example when you retry).
	void hideCirclesOverErrors(Found const& found) {
		if (found.errorLabels.empty()) {
			showHiddenCircles();
			return;
		}

		for (auto circle : found.circles) {
			CCPoint center = worldCenter(circle);
			for (auto label : found.errorLabels) {
				CCRect box = worldBounds(label);
				CCRect area(
					box.origin.x - OVERLAP_MARGIN, box.origin.y - OVERLAP_MARGIN,
					box.size.width + OVERLAP_MARGIN * 2, box.size.height + OVERLAP_MARGIN * 2
				);
				if (area.containsPoint(center)) {
					circle->setVisible(false);
					hiddenCircles().push_back(circle);
					break;
				}
			}
		}
	}
}

// Looks at the screen a few times per second and fixes two things:
//  - Geode's loading circles that stopped turning (for example after changing tabs)
//  - the game's loading circle spinning on top of messages like "No Internet connection!"
// The hook itself only adds a number each frame, and the scan is skipped during levels.
class $modify(SceneWatchdog, CCScheduler) {
	void update(float dt) {
		CCScheduler::update(dt);

		auto director = CCDirector::get();
		if (!director || director->getScheduler() != this) return;

		static float elapsed = 0.f;
		elapsed += dt;
		if (elapsed < SCAN_INTERVAL) return;
		elapsed = 0.f;

		if (PlayLayer::get() || LevelEditorLayer::get()) return;

		bool fixSpinners = misc::enabled("fix-loading-spinners");
		bool fixErrors = misc::enabled("fix-error-loading-circle");
		if (!fixErrors) showHiddenCircles();
		if (!fixSpinners && !fixErrors) return;

		Found found;
		scan(director->getRunningScene(), found);

		if (fixSpinners) {
			for (auto spinner : found.spinners) revive(spinner);
		}
		if (fixErrors) hideCirclesOverErrors(found);
	}
};
