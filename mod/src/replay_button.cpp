#include "replay_button.hpp"
#include <Geode/ui/Notification.hpp>
#include <algorithm>

using namespace geode::prelude;

CCMenuItemSpriteExtra* replays::createButton(GJGameLevel* level, std::function<void()> play, float size) {
	if (!level) return nullptr;

	bool hasReplay = replays::exists(level);

	auto icon = CCSprite::create("replay-icon.png"_spr);
	if (!icon) return nullptr;
	if (!hasReplay) {
		icon->setColor({95, 95, 95}); // gray: nothing to watch yet
		icon->setOpacity(200);
	}

	Ref<GJGameLevel> keepLevel = level;
	auto button = CCMenuItemExt::createSpriteExtra(icon, [keepLevel, hasReplay, play](CCMenuItemSpriteExtra*) {
		Notification::create("Replay callback: entered", NotificationIcon::Info, 1.5f)->show();

		if (!hasReplay) {
			FLAlertLayer::create(
				"No replay yet",
				"Beat this level to save a replay of your run. You can watch it here afterwards.",
				"OK"
			)->show();
			return;
		}

		auto loaded = replays::load(keepLevel);
		if (!loaded) {
			Notification::create(
				"Replay could not be loaded",
				NotificationIcon::Error
			)->show();
			return;
		}

		auto& s = replays::session();
		s.replay = *loaded;
		s.arm(keepLevel);
		play(); // opens the level; the level sees that a replay was armed
	});

	float scale = size / std::max(1.f, icon->getContentSize().width);
	button->setScale(scale);
	button->m_baseScale = scale; // so the press animation returns to this size
	button->setID("replay-button"_spr);
	return button;
}
