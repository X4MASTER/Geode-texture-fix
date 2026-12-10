#include "features.hpp"
#include "utils.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace geode::prelude;

namespace {
	constexpr ccColor3B PURPLE{150, 70, 220};

	// Three tiny round dots under the Parental button
	constexpr float DOT_RADIUS = 1.7f;
	constexpr float DOT_SPACING = 7.f;
	constexpr float DOTS_WIDTH = 24.f;   // size of the area you can tap
	constexpr float DOTS_HEIGHT = 12.f;
	constexpr float DOTS_GAP = 3.f;      // space between the Parental button and the dots
	constexpr ccColor4F DOT_WHITE{1.f, 1.f, 1.f, 1.f};
	constexpr ccColor4F DOT_PRESSED{0.72f, 0.72f, 0.72f, 1.f}; // light gray while held

	// With Texture Loader's row gone, the remaining rows are this much too high (in rows)
	constexpr float ROW_SHIFT = 0.5f;

	// Puts the remaining buttons back in place after the Textures button was removed.
	void restoreRows(CCMenu* menu) {
		if (menu->getLayout()) {
			menu->updateLayout();
			return;
		}

		// No automatic layout: collect the distinct rows and move everything down half a row
		std::vector<float> rows;
		auto children = menu->getChildren();
		if (!children) return;
		for (auto child : CCArrayExt<CCNode*>(children)) {
			if (!typeinfo_cast<CCMenuItem*>(child)) continue;
			float y = child->getPositionY();
			bool known = std::any_of(rows.begin(), rows.end(), [y](float v) { return std::abs(v - y) < 1.f; });
			if (!known) rows.push_back(y);
		}
		if (rows.size() < 2) return;

		std::sort(rows.begin(), rows.end(), std::greater<float>());
		float shift = (rows[0] - rows[1]) * ROW_SHIFT;
		for (auto child : CCArrayExt<CCNode*>(children)) {
			child->setPositionY(child->getPositionY() - shift);
		}
	}

	// A menu laid exactly over another one, so later layout updates can't move our buttons.
	CCMenu* createOverlayMenu(CCMenu* base, std::string const& id) {
		auto overlay = CCMenu::create();
		overlay->setID(id);
		overlay->setContentSize(base->getContentSize());
		overlay->setAnchorPoint(base->getAnchorPoint());
		overlay->ignoreAnchorPointForPosition(base->isIgnoreAnchorPointForPosition());
		overlay->setPosition(base->getPosition());
		overlay->setScale(base->getScale());
		base->getParent()->addChild(overlay, base->getZOrder() + 1);
		overlay->setHandlerPriority(base->getTouchPriority());
		return overlay;
	}

	// Size of a button's picture (before the button itself is scaled)
	CCSize buttonSize(CCMenuItem* button) {
		if (auto extra = typeinfo_cast<CCMenuItemSpriteExtra*>(button)) {
			if (auto image = extra->getNormalImage()) return image->getContentSize();
		}
		return button->getContentSize();
	}

	void tintBackground(CCNode* node, ccColor3B color) {
		if (!node) return;
		if (auto background = typeinfo_cast<CCScale9Sprite*>(node)) background->setColor(color);
		if (auto children = node->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) tintBackground(child, color);
		}
	}

	// A purple "Textures" button that ends up exactly as big as the Parental button.
	CCMenuItemSpriteExtra* createTexturesButton(CCMenuItem* like, std::function<void()> onTap) {
		CCSize want = buttonSize(like);
		float textScale = 0.8f;
		if (auto label = misc::findLabel(like, "parental")) textScale = label->getScale();

		auto sprite = ButtonSprite::create(
			"Textures", static_cast<int>(want.width), true, "goldFont.fnt", "GJ_button_04.png", want.height, textScale
		);
		tintBackground(sprite, PURPLE);

		auto button = CCMenuItemExt::createSpriteExtra(sprite, [onTap](CCMenuItemSpriteExtra*) { onTap(); });

		// Whatever size ButtonSprite gave us, scale the button so it matches Parental
		CCSize actual = sprite->getContentSize();
		float fit = 1.f;
		if (actual.width > 0.f && actual.height > 0.f) {
			fit = std::min(want.width / actual.width, want.height / actual.height);
		}
		float scale = like->getScale() * fit;
		button->setScale(scale);
		button->m_baseScale = scale; // so the press animation returns to this size
		return button;
	}

	// Draws the three dots in one color (clears what was drawn before).
	void paintDots(CCDrawNode* draw, ccColor4F color) {
		draw->clear();
		for (int i = -1; i <= 1; i++) {
			draw->drawDot({DOT_SPACING * i, 0.f}, DOT_RADIUS, color);
		}
	}

	CCNode* createDots() {
		auto holder = CCNode::create();
		holder->setContentSize({DOTS_WIDTH, DOTS_HEIGHT});

		auto draw = CCDrawNode::create();
		draw->setPosition({DOTS_WIDTH / 2, DOTS_HEIGHT / 2});
		paintDots(draw, DOT_WHITE);
		holder->addChild(draw);
		return holder;
	}
}

// Called whenever any button is pressed or let go. Only the three-dot button reacts.
void misc::setDotsPressed(CCMenuItemSpriteExtra* button, bool pressed) {
	static auto const dotsID = "textures-swap-dots"_spr;
	if (button->getID() != dotsID) return;

	auto node = misc::findNode(button, [](CCNode* n) { return typeinfo_cast<CCDrawNode*>(n) != nullptr; });
	if (auto draw = typeinfo_cast<CCDrawNode*>(node)) {
		paintDots(draw, pressed ? DOT_PRESSED : DOT_WHITE);
	}
}

// Texture Loader's big "Textures" button breaks the settings menu layout. It is taken out of
// the menu (and kept hidden, to be triggered later), the other buttons move back into place,
// and a three-dot button under "Parental" swaps Parental with a purple Textures button.
void misc::setupTexturesSwap(OptionsLayer* layer) {
	auto const menuID = "textures-swap-menu"_spr;
	if (misc::hasNodeWithID(layer, menuID)) return; // already done

	// A Graphics button means Texture Loader's button lives in the Graphics menu instead
	if (misc::findItemWithLabel(layer, "graphics")) return;

	auto original = misc::findItemWithLabel(layer, "textures");
	if (!original) return; // Texture Loader is not installed

	auto menu = typeinfo_cast<CCMenu*>(original->getParent());
	if (!menu || !menu->getParent()) return;

	auto parental = misc::findItemWithLabel(menu, "parental");
	if (!parental || parental == original) return;

	// The new button triggers the original one, so keep it alive
	Ref<CCMenuItem> keep = original;
	original->removeFromParentAndCleanup(false);
	restoreRows(menu);

	auto overlay = createOverlayMenu(menu, menuID);

	// Purple Textures button, hidden until the dots are pressed
	auto texturesButton = createTexturesButton(parental, [keep]() { keep->activate(); });
	texturesButton->setPosition(parental->getPosition());
	texturesButton->setVisible(false);
	overlay->addChild(texturesButton);

	// Dots that swap the two buttons (press again to swap back)
	Ref<CCMenuItem> parentalRef = parental;
	Ref<CCMenuItemSpriteExtra> texturesRef = texturesButton;
	auto toggle = CCMenuItemExt::createSpriteExtra(createDots(), [parentalRef, texturesRef](CCMenuItemSpriteExtra*) {
		bool showTextures = !texturesRef->isVisible();
		texturesRef->setVisible(showTextures);
		parentalRef->setVisible(!showTextures);
	});
	toggle->setID("textures-swap-dots"_spr);

	float parentalHeight = buttonSize(parental).height * parental->getScaleY();
	toggle->setPosition({
		parental->getPositionX(),
		parental->getPositionY() - parentalHeight / 2.f - DOTS_GAP - DOTS_HEIGHT / 2.f
	});
	overlay->addChild(toggle);
}
