#include <Geode/modify/LevelInfoLayer.hpp>
#include <algorithm>
#include "replay_button.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 42.f;   // size of the replay button, in points
	constexpr float BUTTON_SPACING = 52.f; // distance between buttons, if the menu has no layout

	// Menu without an automatic layout: put the button above the top one
	void placeAbove(CCMenu* menu, CCNode* button) {
		float x = 0.f;
		float top = 0.f;
		bool first = true;
		if (auto children = menu->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (child == button) continue;
				if (first) x = child->getPositionX();
				top = first ? child->getPositionY() : std::max(top, child->getPositionY());
				first = false;
			}
		}
		button->setPosition({x, top + BUTTON_SPACING});
	}
}

// Level page of an online or saved level. The replay button goes in the column of round
// buttons on the left, where there is free space.
class $modify(ReplayLevelInfo, LevelInfoLayer) {
	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) return false;

		// A replay that was never started shouldn't carry over to this page
		replays::session().pending = false;

		auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("left-side-menu"));
		if (!menu) return true;

		auto button = replays::createButton(level, [this]() { this->onPlay(nullptr); }, BUTTON_SIZE);
		if (!button) return true;

		menu->addChild(button);
		if (menu->getLayout()) menu->updateLayout();
		else placeAbove(menu, button);

		return true;
	}

	// If the normal play button is used, it's never a replay
	void onPlay(CCObject* sender) {
		auto& s = replays::session();
		if (!s.startedFromButton) s.pending = false;
		LevelInfoLayer::onPlay(sender);
	}
};
