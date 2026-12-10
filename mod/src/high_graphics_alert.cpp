#include <Geode/modify/MenuLayer.hpp>
#include "features.hpp"
#include "utils.hpp"

using namespace geode::prelude;

namespace {
	constexpr auto ALERT_SHOWN_KEY = "high-graphics-alert-shown";
}

// Shown once, ever: the Textures swap turns itself off when High Graphics on Mobile is installed.
void misc::maybeShowHighGraphicsAlert() {
#ifndef GEODE_IS_DESKTOP
	if (!misc::highGraphicsLoaded() || !misc::enabled("textures-button-swap")) return;

	auto mod = Mod::get();
	if (mod->getSavedValue<bool>(ALERT_SHOWN_KEY, false)) return;
	mod->setSavedValue(ALERT_SHOWN_KEY, true);

	// Wait a moment so the menu is on screen before the popup opens
	queueInMainThread([]() {
		FLAlertLayer::create(
			"Misc Textures Fix",
			"The <cy>Textures button</c> change is turned off, because <cg>High Graphics on Mobile</c> "
			"is installed. That mod adds a Graphics button, and Texture Loader moves its Textures button "
			"into the Graphics menu.\n\nYou'll only see this message once.",
			"OK"
		)->show();
	});
#endif
}

class $modify(AlertMenuLayer, MenuLayer) {
	bool init() {
		if (!MenuLayer::init()) return false;
		misc::maybeShowHighGraphicsAlert();
		return true;
	}
};
