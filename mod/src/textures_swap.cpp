#include "features.hpp"
#include "utils.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace geode::prelude;

namespace {
	constexpr ccColor3B PURPLE{150, 70, 220};
	constexpr ccColor3B WHITE{255, 255, 255};

	// Three dots under the Parental button
	constexpr float DOTS_WIDTH = 36.f;
	constexpr float DOTS_HEIGHT = 12.f;
	constexpr float DOT_SIZE = 5.f;
	constexpr float DOT_SPACING = 12.f;
	constexpr float DOTS_GAP = 5.f; // space between the Parental button and the dots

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

	// A purple "Textures" button the same size, with the same text size, as `like`.
	ButtonSprite* createTexturesSprite(CCMenuItem* like) {
		CCSize size = buttonSize(like);
		float textScale = 0.8f;
		if (auto label = misc::findLabel(like, "parental")) textScale = label->getScale();

		auto sprite = ButtonSprite::create(
			"Textures", static_cast<int>(size.width), true, "goldFont.fnt", "GJ_button_04.png", size.height, textScale
		);
		tintBackground(sprite, PURPLE);
		return sprite;
	}

	CCNode* createDots() {
		auto dots = CCNode::create();
		dots->setContentSize({DOTS_WIDTH, DOTS_HEIGHT});

		auto frame = CCSpriteFrameCache::get()->spriteFrameByName("smallDot.png");
		for (int i = 0; i < 3; i++) {
			CCNode* dot;
			if (frame) {
				auto sprite = CCSprite::createWithSpriteFrame(frame);
				sprite->setScale(DOT_SIZE / std::max(1.f, sprite->getContentSize().width));
				dot = sprite;
			} else {
				// Fallback if the dot sprite does not exist
				auto label = CCLabelBMFont::create(".", "bigFont.fnt");
				label->setScale(0.5f);
				dot = label;
			}
			dot->setPosition({DOTS_HEIGHT / 2 + DOT_SPACING * i, DOTS_HEIGHT / 2});
			dots->addChild(dot);
		}
		return dots;
	}

	void setDotsColor(CCNode* dots, ccColor3B color) {
		auto children = dots->getChildren();
		if (!children) return;
		for (auto child : CCArrayExt<CCNode*>(children)) {
			if (auto sprite = typeinfo_cast<CCSprite*>(child)) sprite->setColor(color);
			else if (auto label = typeinfo_cast<CCLabelBMFont*>(child)) label->setColor(color);
		}
	}
}

// Texture Loader's big "Textures" button breaks the settings menu layout. It is taken out of
// the menu (and kept hidden, to be triggered later), the other buttons move back into place,
// and a three-dot button under "Parental" swaps Parental with a purple Textures button.
void misc::setupTexturesSwap(OptionsLayer* layer) {
	auto const menuID = "textures-swap-menu"_spr;
	if (misc::hasNodeWithID(layer, menuID)) return; // already done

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
	auto texturesButton = CCMenuItemExt::createSpriteExtra(createTexturesSprite(parental), [keep](CCMenuItemSpriteExtra*) {
		keep->activate();
	});
	texturesButton->setPosition(parental->getPosition());
	texturesButton->setVisible(false);
	overlay->addChild(texturesButton);

	// Dots that swap the two buttons (press again to swap back)
	auto dots = createDots();
	Ref<CCMenuItem> parentalRef = parental;
	Ref<CCMenuItemSpriteExtra> texturesRef = texturesButton;
	Ref<CCNode> dotsRef = dots;
	auto toggle = CCMenuItemExt::createSpriteExtra(dots, [parentalRef, texturesRef, dotsRef](CCMenuItemSpriteExtra*) {
		bool showTextures = !texturesRef->isVisible();
		texturesRef->setVisible(showTextures);
		parentalRef->setVisible(!showTextures);
		setDotsColor(dotsRef, showTextures ? PURPLE : WHITE);
	});
	toggle->setID("textures-swap-dots"_spr);

	float parentalHeight = buttonSize(parental).height * parental->getScaleY();
	toggle->setPosition({parental->getPositionX(), parental->getPositionY() - parentalHeight / 2.f - DOTS_GAP});
	overlay->addChild(toggle);
}
