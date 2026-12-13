#include "replay_store.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

using namespace geode::prelude;

namespace {
	// Geode uses its own path type, so these are left as `auto`
	auto replaysDir() {
		return Mod::get()->getSaveDir() / "replays";
	}

	auto pathFor(GJGameLevel* level) {
		return replaysDir() / replays::fileName(level);
	}

	std::string fileNameOf(auto const& path) {
		std::string fullPath = path.string();
		auto const slash = fullPath.find_last_of("/\\");
		return fullPath.substr(slash == std::string::npos ? 0 : slash + 1);
	}

	std::string legacyLocalFileName(GJGameLevel* level) {
		std::string clean;
		for (char c : std::string(level->m_levelName.c_str())) {
			clean += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
		}
		return "local-" + clean + ".rpl";
	}

	uint64_t localNameHash(std::string const& name) {
		uint64_t hash = 14695981039346656037ull;
		for (unsigned char c : name) {
			hash ^= c;
			hash *= 1099511628211ull;
		}
		return hash;
	}

	std::optional<replays::Replay> readForLevel(auto const& path, GJGameLevel* level, bool renamed) {
		auto bytes = utils::file::readBinary(path);
		if (bytes.isErr()) return std::nullopt;
		auto replay = replays::decode(bytes.unwrap());
		if (!replay || replay->levelVersion != static_cast<uint32_t>(level->m_levelVersion)) {
			return std::nullopt;
		}

		if (replay->formatVersion >= 3) {
			if (replay->levelID != level->m_levelID.value()
				|| replay->levelType != static_cast<int32_t>(level->m_levelType)) return std::nullopt;
			if (level->m_levelID.value() <= 0 && replay->levelName != level->m_levelName.c_str()) {
				return std::nullopt;
			}
		} else if (renamed) {
			return std::nullopt;
		} else if (level->m_levelID.value() <= 0
			&& !replay->levelName.empty()
			&& replay->levelName != level->m_levelName.c_str()) {
			return std::nullopt;
		}
		return replay;
	}
}

// Online levels use their ID; levels only on this device use their name.
std::string replays::fileName(GJGameLevel* level) {
	int id = level->m_levelID.value();
	if (id > 0) return std::to_string(id) + ".rpl";

	std::string clean;
	std::string name(level->m_levelName.c_str());
	for (char c : name) {
		clean += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
	}
	return "local-" + clean + "-" + std::to_string(localNameHash(name)) + ".rpl";
}

std::optional<replays::Replay> replays::load(GJGameLevel* level) {
	if (!level) return std::nullopt;

	auto canonical = fileName(level);
	if (auto replay = readForLevel(pathFor(level), level, false)) return replay;

	std::string legacyName;
	if (level->m_levelID.value() <= 0) {
		legacyName = legacyLocalFileName(level);
		if (auto replay = readForLevel(replaysDir() / legacyName, level, false)) return replay;
	}

	// Version 3 files carry level identity, so a replay remains discoverable if the user
	// renames its .rpl file from the library's storage-folder shortcut.
	auto files = utils::file::readDirectory(replaysDir());
	if (files.isErr()) return std::nullopt;
	for (auto const& path : files.unwrap()) {
		auto name = fileNameOf(path);
		if (!name.ends_with(".rpl") || name == canonical || name == legacyName) continue;
		if (auto replay = readForLevel(path, level, true)) return replay;
	}
	return std::nullopt;
}

bool replays::save(GJGameLevel* level, Replay const& replay) {
	if (!level) return false;

	// Make sure the replays folder exists (it's fine if it already does)
	auto folder = utils::file::createDirectoryAll(replaysDir());
	if (folder.isErr()) {
		log::error("Level Replays: unable to create replay folder: {}", folder.unwrapErr());
		return false;
	}
	if (replay.inputs.size() > MAX_REPLAY_INPUTS) return false;

	return utils::file::writeBinary(pathFor(level), encode(replay)).isOk();
}

bool replays::exists(GJGameLevel* level) {
	return load(level).has_value();
}

std::string replays::librarySummary() {
	auto directory = utils::file::createDirectoryAll(replaysDir());
	if (directory.isErr()) return "Could not create the replay library folder.";

	auto files = utils::file::readDirectory(replaysDir());
	if (files.isErr()) {
		log::warn("Level Replays: unable to read replay library: {}", files.unwrapErr());
		return "Could not read the replay library.";
	}

	std::vector<std::pair<uint64_t, std::string>> entries;
	for (auto const& path : files.unwrap()) {
		std::string name = fileNameOf(path);
		if (!name.ends_with(".rpl")) continue;
		if (name.starts_with("main-")) continue;

		auto bytes = utils::file::readBinary(path);
		if (bytes.isErr()) {
			log::warn("Level Replays: unable to read replay file {}", name);
			continue;
		}
		auto replay = decode(bytes.unwrap());
		if (!replay) {
			log::warn("Level Replays: invalid replay file {}", name);
			continue;
		}

		auto title = replay->levelName.empty() ? name : replay->levelName;
		entries.emplace_back(replay->savedAt, strf("%s - %s - %zu clicks [%s]",
			title.c_str(), formatDuration(replay->seconds()).c_str(), replay->pressCount(), name.c_str()));
	}

	if (entries.empty()) return "No saved replays yet.";

	std::sort(entries.begin(), entries.end(), [](auto const& a, auto const& b) {
		return a.first > b.first;
	});

	std::string summary;
	size_t count = std::min<size_t>(entries.size(), 12);
	summary = "Rename, export, or delete files in the opened folder. Current-format renamed files stay linked to their level.\n";
	for (size_t i = 0; i < count; i++) {
		summary += entries[i].second;
		summary += "\n";
	}
	if (entries.size() > count) {
		summary += strf("...and %zu more. Open the replay folder to manage all files.", entries.size() - count);
	}
	return summary;
}

bool replays::openReplayFolder() {
	auto result = utils::file::createDirectoryAll(replaysDir());
	return result.isOk() && utils::file::openFolder(replaysDir());
}
