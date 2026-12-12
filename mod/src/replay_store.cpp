#include "replay_store.hpp"
#include <cctype>

using namespace geode::prelude;

namespace {
	// Geode uses its own path type, so these are left as `auto`
	auto replaysDir() {
		return Mod::get()->getSaveDir() / "replays";
	}

	auto pathFor(GJGameLevel* level) {
		return replaysDir() / replays::fileName(level);
	}
}

// Online levels and official levels use their ID, levels only on this device use their name.
std::string replays::fileName(GJGameLevel* level) {
	int id = level->m_levelID.value();

	// Official levels (Stereo Madness and so on) are level type 1. The number is used instead of
	// the enum name, because the enum's names differ between versions of the game.
	constexpr int OFFICIAL_LEVEL_TYPE = 1;
	if (id > 0 && static_cast<int>(level->m_levelType) == OFFICIAL_LEVEL_TYPE) {
		return "main-" + std::to_string(id) + ".rpl";
	}
	if (id > 0) return std::to_string(id) + ".rpl";

	std::string clean;
	for (char c : std::string(level->m_levelName.c_str())) {
		clean += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
	}
	return "local-" + clean + ".rpl";
}

std::optional<replays::Replay> replays::load(GJGameLevel* level) {
	if (!level) return std::nullopt;

	// A missing file is just an error result, so there is no separate "does it exist" check
	auto result = utils::file::readBinary(pathFor(level));
	if (result.isErr()) return std::nullopt;

	auto replay = decode(result.unwrap());
	if (!replay) return std::nullopt;

	// A replay only works on the version of the level it was recorded on
	if (replay->levelVersion != static_cast<uint32_t>(level->m_levelVersion)) return std::nullopt;
	return replay;
}

bool replays::save(GJGameLevel* level, Replay const& replay) {
	if (!level) return false;

	// Make sure the replays folder exists (it's fine if it already does)
	auto folder = utils::file::createDirectoryAll(replaysDir());
	(void)folder;

	return utils::file::writeBinary(pathFor(level), encode(replay)).isOk();
}

bool replays::exists(GJGameLevel* level) {
	return load(level).has_value();
}
