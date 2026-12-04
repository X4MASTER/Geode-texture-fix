#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace geode::prelude;

static constexpr auto FIX_MENU_ID = "misc-textures-fix-menu";

// Does this node (or a descendant) contain a label with exactly this text?
static bool hasLabel(CCNode* node, std::string_view text) {
	if (!node) return false;
	if (auto lbl = typeinfo_cast<CCLabelBMFont*>(node)) {
		if (text == lbl->getString()) return true;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (hasLabel(child, text)) return true;
	}
	return false;
}

// Find Texture Loader's button anywhere inside the layer.
static CCMenuItem* findTexturesButton(CCNode* node) {
	if (!node) return nullptr;
	if (auto item = typeinfo_cast<CCMenuItem*>(node)) {
		if (node->getID().find("texture") != std::string::npos ||
			hasLabel(item, "Textures")) {
			return item;
		}
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findTexturesButton(child)) return found;
	}
	return nullptr;
}

// Is our menu already somewhere in the popup?
static bool hasFixMenu(CCNode* node) {
	if (!node) return false;
	if (node->getID() == FIX_MENU_ID) return true;
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (hasFixMenu(child)) return true;
	}
	return false;
}

// Find the slider that is highest on screen (the Music slider).
static void findHighestSlider(CCNode* node, Slider*& best) {
	if (!node) return;
	if (auto slider = typeinfo_cast<Slider*>(node)) {
		if (!best || slider->getPositionY() > best->getPositionY()) best = slider;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		findHighestSlider(child, best);
	}
}

static void fixLayer(OptionsLayer* layer) {
	auto main = layer->m_mainLayer;
	if (!main || hasFixMenu(layer)) return;

	auto original = findTexturesButton(layer);
	if (!original) return;

	auto oldMenu = typeinfo_cast<CCMenu*>(original->getParent());
	if (!oldMenu) return;

	// Keep the original button alive: the new "T" button triggers it.
	Ref<CCMenuItem> keep = original;
	int prio = oldMenu->getTouchPriority();
	original->removeFromParentAndCleanup(false);

	// Put the remaining buttons back where they belong
	if (oldMenu->getLayout()) {
		oldMenu->updateLayout();
	} else {
		std::vector<float> ys;
		for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
			if (typeinfo_cast<CCMenuItem*>(child)) {
				float y = child->getPositionY();
				bool known = false;
				for (auto v : ys) if (std::abs(v - y) < 1.f) known = true;
				if (!known) ys.push_back(y);
			}
		}
		if (ys.size() >= 2) {
			std::sort(ys.begin(), ys.end(), std::greater<float>());
			float shift = (ys[0] - ys[1]) * 0.5f; // half a row
			for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
				child->setPositionY(child->getPositionY() - shift);
			}
		}
	}

	// Place the button next to the Music/SFX sliders, using the Music slider as a reference.
	// It goes in the same parent as the sliders, so it follows the popup animation.
	Slider* musicSlider = nullptr;
	findHighestSlider(layer, musicSlider);

	CCNode* parent = main;
	CCPoint local;
	if (musicSlider && musicSlider->getParent()) {
		parent = musicSlider->getParent();
		// Empty area left of the sliders: 147 points left of the slider center, 11 points below it
		local = ccp(musicSlider->getPositionX() - 147.f, musicSlider->getPositionY() - 11.f);
	} else {
		// Fallback: same spot, computed from the popup's main layer
		auto winSize = CCDirector::get()->getWinSize();
		CCPoint target = {winSize.width / 2 - 147.f, 94.f};
		CCPoint anchorOffset = main->isIgnoreAnchorPointForPosition() ? CCPointZero : main->getAnchorPointInPoints();
		local = ccp(
			target.x - main->getPositionX() + anchorOffset.x,
			target.y - main->getPositionY() + anchorOffset.y
		);
	}

	auto menu = CCMenu::create();
	menu->setID(FIX_MENU_ID);
	menu->setPosition({0.f, 0.f});
	parent->addChild(menu, 100);
	menu->setHandlerPriority(prio);

	auto label = CCLabelBMFont::create("T", "bigFont.fnt");
	auto sprite = CircleButtonSprite::create(label, CircleBaseColor::Green, CircleBaseSize::Small);
	auto button = CCMenuItemExt::createSpriteExtra(sprite, [keep](CCMenuItemSpriteExtra*) {
		keep->activate();
	});
	button->setID("textures-button"_spr);
	button->setPosition(local);
	menu->addChild(button);
}

class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();

		// Wait a frame so Texture Loader has finished adding its button
		Ref<OptionsLayer> self = this;
		queueInMainThread([self]() {
			fixLayer(self);
		});
	}
};
