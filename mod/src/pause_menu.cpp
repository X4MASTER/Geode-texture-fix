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
	constexpr float DEFAULT_SIZE = 25.f;  // size used if there are no other buttons to match

	// The same touch priority as the pause menu's own buttons, or ours would not get taps
	int menuTouchPriority(CCNode* layer, int fallback) {
		if (auto children = layer->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (auto menu = typeinfo_cast<CCMenu*>(child)) return menu->getTouchPriority();
			}
		}
		return fallback;
	}

	// How big the buttons in this column are, so ours matches them
	float neighbourSize(CCMenu* column) {
		if (auto children = column->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (typeinfo_cast<CCMenuItem*>(child)) return child->getContentSize().width * child->getScaleX();
			}
		}
		return DEFAULT_SIZE;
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

	CCMenuItemSpriteExtra* createSpeedButton(float size) {
		auto label = CCLabelBMFont::create(
			replays::strf("%.1gx", replays::session().playbackSpeed()).c_str(),
			"bigFont.fnt"
		);
		if (!label) return nullptr;
		label->setScale(size / std::max(1.f, label->getContentSize().height));

		Ref<CCLabelBMFont> keepLabel = label;
		auto button = CCMenuItemExt::createSpriteExtra(label, [keepLabel](CCMenuItemSpriteExtra*) {
			auto& session = replays::session();
			session.cyclePlaybackSpeed();
			keepLabel->setString(replays::strf("%.1gx", session.playbackSpeed()).c_str());
		});
		button->setID("replay-speed-button"_spr);
		return button;
	}

	// A picture centered inside a square of the given size
	CCSprite* createPicture(char const* file, float size) {
		auto sprite = CCSprite::create(file);
		if (!sprite) return nullptr;
		sprite->setScale(size / std::max(1.f, sprite->getContentSize().width));
		sprite->setPosition({size / 2, size / 2});
		return sprite;
	}
}

// While a replay is playing, the pause menu gets a "</>" button that turns the debug overlay on and off.
class $modify(ReplayPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto& s = replays::session();
		if (!s.playing) return;

		auto column = typeinfo_cast<CCMenu*>(this->getChildByID("right-button-menu"));
		float size = column ? neighbourSize(column) : DEFAULT_SIZE;
		auto speedButton = createSpeedButton(size);

		// Gray picture when the overlay is off, green when it is on. Both are there, one is hidden.
		auto off = createPicture("debug-off.png"_spr, size);
		auto on = createPicture("debug-on.png"_spr, size);
		if (!off || !on) return;
		off->setVisible(!s.debug);
		on->setVisible(s.debug);

		auto icon = CCNode::create();
		icon->setContentSize({size, size});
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
		if (column) {
			addToColumn(column, button);
			if (speedButton) addToColumn(column, speedButton);
			return;
		}

		// Otherwise: its own menu, at the free spot under that column
		auto winSize = CCDirector::get()->getWinSize();
		button->setPosition({winSize.width - FALLBACK_RIGHT_MARGIN, winSize.height - FALLBACK_TOP_MARGIN});
		if (speedButton) {
			speedButton->setPosition({
				winSize.width - FALLBACK_RIGHT_MARGIN,
				winSize.height - FALLBACK_TOP_MARGIN - COLUMN_SPACING
			});
		}

		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		menu->addChild(button);
		if (speedButton) menu->addChild(speedButton);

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
