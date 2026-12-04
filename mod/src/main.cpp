#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <cctype>
#include <string>

using namespace geode::prelude;

// Widest the one-line "Menu Music" label may be (in points), so it stays inside the popup
static constexpr float MAX_LABEL_WIDTH = 60.f;

static std::string normalize(std::string s) {
	for (auto& c : s) {
		if (c == '\n' || c == '\r') c = ' ';
		else c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}

static CCLabelBMFont* findMenuMusicLabel(CCNode* node) {
	if (!node) return nullptr;
	if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
		if (normalize(label->getString()) == "menu music") return label;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findMenuMusicLabel(child)) return found;
	}
	return nullptr;
}

// The vanilla "Menu Music" label is wrapped onto two lines. Replace it with a one-line label.
static bool fixMenuMusicLabel(OptionsLayer* layer) {
	auto old = findMenuMusicLabel(layer);
	if (!old || !old->getParent()) return false;

	auto fixedID = "menu-music-label"_spr;
	if (old->getID() == fixedID) return true;

	auto fresh = CCLabelBMFont::create("Menu Music", "bigFont.fnt");
	fresh->setID(fixedID);
	fresh->setAnchorPoint(old->getAnchorPoint());
	fresh->setPosition(old->getPosition());
	fresh->setColor(old->getColor());
	fresh->setOpacity(old->getOpacity());

	float scale = old->getScale();
	float width = fresh->getContentSize().width * scale;
	if (width > MAX_LABEL_WIDTH) scale *= MAX_LABEL_WIDTH / width;
	fresh->setScale(scale);

	old->getParent()->addChild(fresh, old->getZOrder());
	old->removeFromParent();
	return true;
}

class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();

		if (!fixMenuMusicLabel(this)) {
			// Not there yet: try once more next frame
			Ref<OptionsLayer> self = this;
			queueInMainThread([self]() {
				fixMenuMusicLabel(self);
			});
		}
	}
};
