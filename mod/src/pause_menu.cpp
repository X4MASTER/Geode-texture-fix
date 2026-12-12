#include <Geode/modify/PauseLayer.hpp>
#include <algorithm>
#include "debug_overlay.hpp"
#include "session.hpp"

using namespace geode::prelude;

namespace {
	// Used only if the pause menu has no column of buttons on the right to join
	constexpr float FALLBACK_RIGHT_MARGIN = 35.f;
	constexpr float FALLBACK_TOP_MARGIN = 137.f;
	constexpr float COLUMN_SPACING = 34.f;

	// A round button with "</>" on it
	CircleButtonSprite* createCircle(CircleBaseColor color) {
		auto label = CCLabelBMFont::create("</>", "bigFont.fnt");
		label->setScale(0.4f);
		return CircleButtonSprite::create(label, color, CircleBaseSize::Small);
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

	// Joins a column of buttons: the menu's layout places it, or it goes below the lowest one
	void addToColumn(CCMenu* menu, CCNode* button) {
		if (menu->getLayout()) {
			menu->addChild(button);
			menu->updateLayout();
			return;
		}

		float x = 0.f;
		float lowest = 0.f;
		bool first = true;
		if (auto children = menu->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (first) x = child->getPositionX();
				lowest = first ? child->getPositionY() : std::min(lowest, child->getPositionY());
				first = false;
			}
		}
		button->setPosition({x, lowest - COLUMN_SPACING});
		menu->addChild(button);
	}
}

// While a replay is playing, the pause menu gets a "</>" button that turns the debug overlay on and off.
class $modify(ReplayPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto& s = replays::session();
		if (!s.playing) return;

		// Gray when the overlay is off, green when it is on. Both are drawn, one is hidden.
		auto off = createCircle(CircleBaseColor::Gray);
		auto on = createCircle(CircleBaseColor::Green);
		off->setVisible(!s.debug);
		on->setVisible(s.debug);

		CCSize size = off->getContentSize();
		auto icon = CCNode::create();
		icon->setContentSize(size);
		off->setPosition({size.width / 2, size.height / 2});
		on->setPosition({size.width / 2, size.height / 2});
		icon->addChild(off);
		icon->addChild(on);

		Ref<CCNode> offRef = off;
		Ref<CCNode> onRef = on;
		auto button = CCMenuItemExt::createSpriteExtra(icon, [offRef, onRef](CCMenuItemSpriteExtra*) {
			auto& session = replays::session();
			session.debug = !session.debug;
			offRef->setVisible(!session.debug);
			onRef->setVisible(session.debug);

			if (auto layer = PlayLayer::get()) {
				if (session.debug) replays::overlay::show(layer);
				else replays::overlay::hide(layer);
			}
		});
		button->setID("replay-debug-button"_spr);

		// Best place: the column of round buttons on the right, so it never overlaps another button
		if (auto column = typeinfo_cast<CCMenu*>(this->getChildByID("right-button-menu"))) {
			addToColumn(column, button);
			return;
		}

		// Otherwise: its own menu, at the free spot under that column
		auto winSize = CCDirector::get()->getWinSize();
		button->setPosition({winSize.width - FALLBACK_RIGHT_MARGIN, winSize.height - FALLBACK_TOP_MARGIN});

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
