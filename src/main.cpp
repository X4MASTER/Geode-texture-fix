#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <algorithm>
#include <cmath>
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
static CCMenuItemSpriteExtra* findTexturesButton(CCNode* node) {
	if (!node) return nullptr;
	if (auto item = typeinfo_cast<CCMenuItemSpriteExtra*>(node)) {
		if (node->getID().find("texture") != std::string::npos ||
			hasLabel(item->getNormalImage(), "Textures")) {
			return item;
		}
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findTexturesButton(child)) return found;
	}
	return nullptr;
}

static void fixLayer(OptionsLayer* layer) {
	auto btn = findTexturesButton(layer);
	if (!btn) return;

	auto oldMenu = typeinfo_cast<CCMenu*>(btn->getParent());
	if (!oldMenu) return;
	// Already moved by us
	if (oldMenu->getID() == FIX_MENU_ID) return;

	// Take the button out of the old menu
	Ref<CCMenuItemSpriteExtra> keep = btn;
	btn->removeFromParentAndCleanup(false);

	// Put the other buttons back where they belong
	if (oldMenu->getLayout()) {
		oldMenu->updateLayout();
	} else {
		std::vector<float> ys;
		for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
			if (typeinfo_cast<CCMenuItemSpriteExtra*>(child)) {
				float y = child->getPositionY();
				bool known = false;
				for (auto v : ys) if (std::abs(v - y) < 1.f) known = true;
				if (!known) ys.push_back(y);
			}
		}
		if (ys.size() >= 2) {
			std::sort(ys.begin(), ys.end(), std::greater<float>());
			float rowHeight = ys[0] - ys[1];
			float shift = rowHeight * static_cast<float>(Mod::get()->getSettingValue<double>("shift-rows"));
			for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
				child->setPositionY(child->getPositionY() - shift);
			}
		}
	}

	// Own menu attached directly to the layer, which is not scaled by the pop-in animation
	auto menu = CCMenu::create();
	menu->setID(FIX_MENU_ID);
	menu->setPosition({0.f, 0.f});
	layer->addChild(menu, 100);
	menu->setHandlerPriority(oldMenu->getTouchPriority());

	float scale = static_cast<float>(Mod::get()->getSettingValue<double>("scale"));
	keep->setPosition({
		static_cast<float>(Mod::get()->getSettingValue<double>("pos-x")),
		static_cast<float>(Mod::get()->getSettingValue<double>("pos-y"))
	});
	menu->addChild(keep);
	keep->setScale(0.f);
	keep->m_baseScale = scale;
	keep->runAction(CCEaseBackOut::create(CCScaleTo::create(0.25f, scale)));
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
