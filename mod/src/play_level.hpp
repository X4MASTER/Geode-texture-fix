#pragma once

#include <Geode/Geode.hpp>

namespace replays {
	using namespace geode::prelude;

	// Builds the scene of a level. The game's signature differs between versions, so both are tried.
	template <class Layer = PlayLayer>
	CCScene* makeLevelScene(GJGameLevel* level) {
		if constexpr (requires { Layer::scene(level, false, false); }) return Layer::scene(level, false, false);
		else return Layer::scene(level, false);
	}

	// Opens a level the way the main levels screen does
	inline void openLevel(GJGameLevel* level) {
		CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, makeLevelScene(level)));
	}
}
