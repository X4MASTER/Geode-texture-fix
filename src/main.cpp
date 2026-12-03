#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>

using namespace geode::prelude;

// Recursively look for a label with the given text inside a node.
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

// Find the Texture Loader button anywhere inside the layer.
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

class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();

		// Wait one frame so Texture Loader (and any layout) has finished adding its button.
		Ref<OptionsLayer> self = this;
		queueInMainThread([self]() {
			auto btn = findTexturesButton(self);
			if (!btn || !btn->getParent()) return;

			auto parent = btn->getParent();
			// Target position given in screen/world points
			CCPoint world = {
				static_cast<float>(Mod::get()->getSettingValue<double>("pos-x")),
				static_cast<float>(Mod::get()->getSettingValue<double>("pos-y"))
			};
			btn->setScale(static_cast<float>(Mod::get()->getSettingValue<double>("scale")));
			btn->setPosition(parent->convertToNodeSpace(world));
			// Make the button's "base" scale match so the press animation doesn't reset it
			btn->m_baseScale = btn->getScale();
		});
	}
};
