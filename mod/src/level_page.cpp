#include <Geode/modify/LevelInfoLayer.hpp>
#include "replays.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 42.f;   // size of the replay button, in points
	constexpr float BUTTON_GAP = 30.f;    // space between the play button and the replay button

	// The big play button inside the play menu
	CCNode* findPlayButton(CCMenu* menu) {
		if (auto byID = menu->getChildByID("play-button")) return byID;

		CCNode* biggest = nullptr;
		if (auto children = menu->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (!typeinfo_cast<CCMenuItemSpriteExtra*>(child)) continue;
				if (!biggest || child->getContentSize().width > biggest->getContentSize().width) biggest = child;
			}
		}
		return biggest;
	}
}

class $modify(ReplayLevelInfo, LevelInfoLayer) {
	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) return false;

		// A replay that was never started shouldn't carry over to this page
		replays::session().pending = false;

		auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("play-menu"));
		if (!menu) return true;
		auto playButton = findPlayButton(menu);
		if (!playButton) return true;

		bool hasReplay = replays::exists(level);

		auto icon = CCSprite::create("replay-icon.png"_spr);
		if (!icon) return true;
		if (!hasReplay) {
			icon->setColor({95, 95, 95}); // gray: nothing to watch yet
			icon->setOpacity(200);
		}

		auto button = CCMenuItemExt::createSpriteExtra(icon, [this, level, hasReplay](CCMenuItemSpriteExtra*) {
			if (!hasReplay) {
				FLAlertLayer::create(
					"No replay yet",
					"Beat this level to save a replay of your run. You can watch it here afterwards.",
					"OK"
				)->show();
				return;
			}

			auto loaded = replays::load(level);
			if (!loaded) return;

			auto& s = replays::session();
			s.replay = *loaded;
			s.pending = true;
			s.startedFromButton = true;
			this->onPlay(nullptr); // the normal play button does all the loading
			s.startedFromButton = false;
		});

		float scale = BUTTON_SIZE / std::max(1.f, icon->getContentSize().width);
		button->setScale(scale);
		button->m_baseScale = scale;
		button->setID("replay-button"_spr);
		button->setPosition({
			playButton->getPositionX() + playButton->getContentSize().width * playButton->getScaleX() / 2.f + BUTTON_GAP,
			playButton->getPositionY()
		});
		menu->addChild(button);

		return true;
	}

	// If the normal play button is used, it's never a replay
	void onPlay(CCObject* sender) {
		auto& s = replays::session();
		if (!s.startedFromButton) s.pending = false;
		LevelInfoLayer::onPlay(sender);
	}
};
