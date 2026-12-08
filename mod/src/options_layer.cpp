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

		// Wait one frame so Texture Loader has added its button first
		queueInMainThread([self]() {
			if (misc::enabled("textures-button-swap")) misc::setupTexturesSwap(self);
		});
	}
};
