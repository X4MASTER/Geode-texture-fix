#include <Geode/modify/LevelPage.hpp>
#include "replay_button.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 40.f;
	constexpr float OFFSET_X = 150.f; // from the middle of the screen
	constexpr float OFFSET_Y = 20.f;

	// (Re)builds the replay button for the level this page shows.
	// Pages are reused when you scroll, so the button is rebuilt every time.
	void refreshButton(LevelPage* page) {
		auto const menuID = "replay-menu"_spr;
		if (auto old = page->getChildByID(menuID)) old->removeFromParent();

		auto level = page->m_level;
		if (!level) return;

		auto button = replays::createButton(level, [page]() { page->onPlay(nullptr); }, BUTTON_SIZE);
		if (!button) return;

		auto winSize = CCDirector::get()->getWinSize();
		button->setPosition({winSize.width / 2 + OFFSET_X, winSize.height / 2 + OFFSET_Y});

		auto menu = CCMenu::create();
		menu->setID(menuID);
		menu->setPosition({0.f, 0.f});
		menu->addChild(button);
		page->addChild(menu, 10);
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

	// If the normal play button is used, it's never a replay
	void onPlay(CCObject* sender) {
		auto& s = replays::session();
		if (!s.startedFromButton) s.pending = false;
		LevelPage::onPlay(sender);
	}
};
