#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include "replay_button.hpp"
#include "replay_store.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 42.f;    // size of the replay button, in points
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

	void showReplayLibrary() {
		auto summary = replays::librarySummary();
		createQuickPopup(
			"Replay Library",
			summary,
			"Close",
			"Open folder",
			[](FLAlertLayer*, bool openFolder) {
				if (openFolder && !replays::openReplayFolder()) {
					Notification::create("Could not open the replay folder", NotificationIcon::Error)->show();
				}
			}
		);
	}
}

// Level page of an online or saved level. The replay button goes in the column of round
// buttons on the left, where there is free space.
class $modify(ReplayLevelInfo, LevelInfoLayer) {
	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) return false;

		auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("left-side-menu"));
		if (!menu) return true;

		auto button = replays::createButton(level, [this]() { this->onPlay(nullptr); }, BUTTON_SIZE);
		if (!button) return true;

		menu->addChild(button);
		if (menu->getLayout()) menu->updateLayout();
		else placeAbove(menu, button);

		auto label = CCLabelBMFont::create("LIB", "bigFont.fnt");
		if (!label) return true;
		label->setScale(0.55f);
		auto libraryButton = CCMenuItemExt::createSpriteExtra(label, [](CCMenuItemSpriteExtra*) {
			showReplayLibrary();
		});
		libraryButton->setID("replay-library-button"_spr);
		menu->addChild(libraryButton);
		if (menu->getLayout()) menu->updateLayout();
		else placeAbove(menu, libraryButton);

		return true;
	}
};
