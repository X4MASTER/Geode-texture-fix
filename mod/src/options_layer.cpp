#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include "features.hpp"
#include "utils.hpp"

using namespace geode::prelude;

// The settings menu is the only place that needs more than one fix, so it has a single hook.
class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();

		Ref<OptionsLayer> self = this;

		if (misc::enabled("fix-menu-music-label") && !misc::fixMenuMusicLabel(this)) {
			// Label is not there yet: try once more next frame
			queueInMainThread([self]() {
				if (misc::enabled("fix-menu-music-label")) misc::fixMenuMusicLabel(self);
			});
		}

		// On PC, and with High Graphics on Mobile, the settings menu has a Graphics button and
		// Texture Loader puts its Textures button there, so there is nothing to swap.
#ifndef GEODE_IS_DESKTOP
		if (misc::highGraphicsLoaded()) return;

		// Wait one frame so Texture Loader has added its button first
		queueInMainThread([self]() {
			if (misc::enabled("textures-button-swap")) misc::setupTexturesSwap(self);
		});
#endif
	}
};
