#include <Geode/modify/LevelPage.hpp>
#include "play_level.hpp"
#include "replay_button.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 40.f;
	// Free space between the level card and the right arrow, level with the middle of the card
	constexpr float OFFSET_X = 212.f; // from the middle of the screen
	constexpr float OFFSET_Y = 60.f;

	int menuTouchPriority(CCNode* node, int fallback) {
		for (auto ancestor = node; ancestor; ancestor = ancestor->getParent()) {
			if (auto children = ancestor->getChildren()) {
				for (auto child : CCArrayExt<CCNode*>(children)) {
					if (child == node) continue;
					if (auto menu = typeinfo_cast<CCMenu*>(child)) return menu->getTouchPriority();
				}
			}
		}
		return fallback;
	}

	// (Re)builds the replay button for the level this page shows.
	// Pages are reused when you scroll, so the button is rebuilt every time.
	void refreshButton(LevelPage* page) {
		auto const menuID = "replay-menu"_spr;
		if (auto old = page->getChildByID(menuID)) old->removeFromParent();

		// Pages like "Coming Soon!" have no real level behind them
		auto level = page->m_level;
		if (!level || level->m_levelID.value() <= 0 || level->m_levelName.c_str()[0] == '\0') return;

		Ref<GJGameLevel> keepLevel = level;
		auto button = replays::createButton(level, [keepLevel]() { replays::openLevel(keepLevel); }, BUTTON_SIZE);
		if (!button) return;

		auto winSize = CCDirector::get()->getWinSize();
		button->setPosition({winSize.width / 2 + OFFSET_X, winSize.height / 2 + OFFSET_Y});

		auto menu = CCMenu::create();
		menu->setID(menuID);
		menu->setPosition({0.f, 0.f});
		menu->addChild(button);
		int priority = menuTouchPriority(page, menu->getTouchPriority());
		page->addChild(menu, 10);

		Ref<CCMenu> keepMenu = menu;
		queueInMainThread([keepMenu, priority]() {
			if (keepMenu->getParent() && keepMenu->isRunning()) keepMenu->setHandlerPriority(priority);
		});
	}
}

// The official levels (Stereo Madness and so on) have no level page, only these big cards.
class $modify(ReplayLevelPage, LevelPage) {
	bool init(GJGameLevel* level) {
		if (!LevelPage::init(level)) return false;
		refreshButton(this);
		return true;
	}

	void updateDynamicPage(GJGameLevel* level) {
		LevelPage::updateDynamicPage(level);
		refreshButton(this);
	}
};
