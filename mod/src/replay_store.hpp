#pragma once

#include <Geode/Geode.hpp>
#include <optional>
#include <string>
#include <vector>
#include "replay_format.hpp"

// Where replays live on disk: one file per level in the mod's save folder.
namespace replays {
	// Canonical file name of a level's replay, like "74482.rpl" or "local-Level-123.rpl"
	std::string fileName(GJGameLevel* level);

	// The saved replay. Nothing if there is none, it is broken, or the level was updated since.
	std::optional<Replay> load(GJGameLevel* level);

	bool save(GJGameLevel* level, Replay const& replay);
	bool exists(GJGameLevel* level);
	// The replay library as Markdown, for the library popup
	std::string librarySummary();
	bool openReplayFolder();
}
