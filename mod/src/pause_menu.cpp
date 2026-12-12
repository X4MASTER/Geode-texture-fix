#include <Geode/modify/PauseLayer.hpp>
#include "debug_overlay.hpp"
#include "session.hpp"

using namespace geode::prelude;

namespace {
	constexpr float ICON_SIZE = 34.f;
	constexpr float CORNER_MARGIN = 30.f; // distance from the top right corner of the screen

	// A round button: gray when the debug overlay is off, green when it is on
	void paintIcon(CCDrawNode* draw, bool on) {
		draw->clear();
		draw->drawDot({0.f, 0.f}, ICON_SIZE / 2, {0.04f, 0.04f, 0.04f, 1.f});
		draw->drawDot({0.f, 0.f}, ICON_SIZE / 2 - 2.f, on ? ccColor4F{0.30f, 0.80f, 0.35f, 1.f} : ccColor4F{0.40f, 0.40f, 0.40f, 1.f});
	}

	// The same touch priority as the pause menu's own buttons, or ours would not get taps
	int menuTouchPriority(CCNode* layer, int fallback) {
		if (auto children = layer->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (auto menu = typeinfo_cast<CCMenu*>(child)) return menu->getTouchPriority();
			}
		}
		return fallback;
	}
}

// While a replay is playing, the pause menu gets a "</>" button that turns the debug overlay on and off.
class $modify(ReplayPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto& s = replays::session();
		if (!s.playing) return;

		float half = ICON_SIZE / 2;

		auto icon = CCNode::create();
		icon->setContentSize({ICON_SIZE, ICON_SIZE});

		auto draw = CCDrawNode::create();
		draw->setPosition({half, half});
		paintIcon(draw, s.debug);
		icon->addChild(draw);

		auto label = CCLabelBMFont::create("</>", "bigFont.fnt");
		label->setScale(0.4f);
		label->setPosition({half, half});
		icon->addChild(label);

		Ref<CCDrawNode> drawRef = draw;
		auto button = CCMenuItemExt::createSpriteExtra(icon, [drawRef](CCMenuItemSpriteExtra*) {
			auto& session = replays::session();
			session.debug = !session.debug;
			paintIcon(drawRef, session.debug);

			if (auto layer = PlayLayer::get()) {
				if (session.debug) replays::overlay::show(layer);
				else replays::overlay::hide(layer);
			}
		});
		button->setID("replay-debug-button"_spr);

		auto winSize = CCDirector::get()->getWinSize();
		button->setPosition({winSize.width - CORNER_MARGIN, winSize.height - CORNER_MARGIN});

		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		menu->addChild(button);

		int priority = menuTouchPriority(this, menu->getTouchPriority());
		this->addChild(menu, 100);

		// The pause menu is still being built here, so the menu is not on screen yet and the
		// touch system doesn't know it. Changing its priority now crashes the game, so it's
		// done a moment later, once the menu is running.
		Ref<CCMenu> menuRef = menu;
		queueInMainThread([menuRef, priority]() {
			if (menuRef->getParent() && menuRef->isRunning()) menuRef->setHandlerPriority(priority);
		});
	}
};
