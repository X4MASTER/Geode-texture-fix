#include "session.hpp"

using namespace geode::prelude;

replays::Session& replays::session() {
	static Session instance;
	return instance;
}

bool replays::enabled(char const* setting) {
	return Mod::get()->getSettingValue<bool>(setting);
}
