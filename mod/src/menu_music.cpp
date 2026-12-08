#include "features.hpp"
#include "utils.hpp"

using namespace geode::prelude;

namespace {
	// Widest the one-line label may be (in points), so it stays inside the popup
	constexpr float MAX_LABEL_WIDTH = 60.f;
}

// The vanilla "Menu Music" label is split onto two lines. Swap it for a one-line label
// in the same place, shrinking it only if it would be too wide.
bool misc::fixMenuMusicLabel(OptionsLayer* layer) {
	auto old = misc::findLabel(layer, "menu music");
	if (!old || !old->getParent()) return false;

	auto const fixedID = "menu-music-label"_spr;
	if (old->getID() == fixedID) return true; // already fixed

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
