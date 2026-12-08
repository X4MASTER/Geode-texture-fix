#pragma once

#include <Geode/Geode.hpp>

// Each fix lives in its own .cpp file. The settings menu fixes are called from options_layer.cpp.
namespace misc {
	// Shows "Menu Music" on one line. Returns false if the label was not found.
	bool fixMenuMusicLabel(OptionsLayer* layer);

	// Replaces Texture Loader's big Textures button with a three-dot swap button.
	void setupTexturesSwap(OptionsLayer* layer);
}
