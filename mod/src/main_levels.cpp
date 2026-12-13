#include <Geode/modify/LevelPage.hpp>
#include <Geode/ui/Notification.hpp>
#include "play_level.hpp"
#include "replay_button.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 40.f;
	// Free space between the level card and the right arrow, level with the middle of the card
	constexpr float OFFSET_X = 212.f; // from the middle of the screen
	constexpr float OFFSET_Y = 60.f;

	// The official levels are not stored in the level object. The game copies the level's data
	// from its own built-in list into the object just before the level opens.
	template <class Manager = LocalLevelManager>
	void loadOfficialLevelData(GJGameLevel* level) {
		if constexpr (requires { Manager::sharedState()->getMainLevelString(level->m_levelID.value()); }) {
			level->m_levelString = Manager::sharedState()->getMainLevelString(level->m_levelID.value());
		}
	}

	// Opens an official level the way the game does when you tap its card. Calling the game's
	// onPlay with no tap behind it does nothing, and opening the scene ourselves skips the step
	// that loads the level's data. The page's own last step does both, so it is used when it exists.
	template <class Page>
	void startOfficialLevel(Page* page) {
		auto level = page->m_level;
		if (!level) return;

		log::info("Level Replays: replay button tapped on official level {} ({})",
			level->m_levelID.value(), level->m_levelName.c_str());

		// Temporary on-screen messages, to see which step is reached
		auto say = [](std::string const& text) {
			Notification::create(text, NotificationIcon::Info, 2.5f)->show();
		};

		if constexpr (requires { page->playStep3(); }) {
			say("Replay 1/2: tapped, starting with playStep3");
			log::info("Level Replays: starting through the page's own playStep3");
			page->playStep3();
		} else {
			say("Replay 1/2: tapped, playStep3 missing, using fallback");
			log::info("Level Replays: playStep3 is not available, loading the level data and opening the scene");
			loadOfficialLevelData(level);
			replays::openLevel(level);
		}
	}

	// (Re)builds the replay button for the level this page shows.
	// Pages are reused when you scroll, so the button is rebuilt every time.
	void refreshButton(LevelPage* page) {
		auto const menuID = "replay-menu"_spr;
		if (auto old = page->getChildByID(menuID)) old->removeFromParent();

		// Pages like "Coming Soon!" have no real level behind them
		auto level = page->m_level;
		if (!level || level->m_levelID.value() <= 0 || level->m_levelName.c_str()[0] == '\0') return;

		auto button = replays::createButton(level, [page]() { startOfficialLevel(page); }, BUTTON_SIZE);
		if (!button) return;

		// Temporary: once per game launch, proves this build is installed and the button was added
		static bool announced = false;
		if (!announced) {
			announced = true;
			Notification::create(
				replays::strf("Level Replays %s: main level button added", Mod::get()->getVersion().toVString().c_str()),
				NotificationIcon::Info, 3.f
			)->show();
		}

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
};
