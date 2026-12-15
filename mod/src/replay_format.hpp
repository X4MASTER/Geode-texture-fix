#pragma once

// The replay data and its file format. This file and replay_format.cpp use only the standard
// library (no game code), so they can be compiled and tested on their own (see tests/).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace replays {
	// The game runs its physics at this many steps per second by default
	constexpr double STEPS_PER_SECOND = 240.0;
	constexpr size_t MAX_REPLAY_INPUTS = 2'000'000;

	// One press or release of a button
	struct Input {
		uint32_t frame = 0;     // physics step since the attempt started
		bool down = false;      // pressed (true) or released (false)
		bool player1 = true;    // player 1 or player 2
		uint8_t button = 1;     // 1 = jump, 2 and 3 = left and right (platformer)
	};

	struct Replay {
		// What was recorded. Format v3 stores the level identity to support renamed replay files.
		int32_t levelID = 0;
		int32_t levelType = 0;
		uint32_t levelVersion = 0;
		std::string levelName;
		std::string gameVersion;     // empty if unknown (replays from v1.0.x)
		uint64_t savedAt = 0;        // unix time in seconds, 0 if unknown
		uint32_t totalSteps = 0;     // steps from the start to the end of the level
		std::vector<Input> inputs;

		// Filled in when a file is read
		uint8_t formatVersion = 3;
		size_t fileSize = 0;

		size_t pressCount() const;
		double seconds() const { return totalSteps / STEPS_PER_SECOND; }
	};

	std::vector<uint8_t> encode(Replay const& replay);

	// Returns nothing if the data is not a valid replay (wrong, cut off or out of order).
	std::optional<Replay> decode(std::vector<uint8_t> const& bytes);

	// Text helpers
	std::string strf(char const* format, ...);   // printf into a std::string
	std::string formatDuration(double seconds);  // "1:23.4", or "1:02:03.4" for long runs
	std::string formatSize(size_t bytes);        // "512 B", "2.0 KB", "5.0 MB"
	std::string formatDate(uint64_t unixSeconds); // "2026-12-12 14:03" in local time, "unknown" for 0

	// ---- The replay library list ----

	// One saved replay, as shown in the library
	struct LibraryEntry {
		std::string name;       // level name, or the file name if the replay has none
		std::string file;       // file name on disk
		double seconds = 0;
		size_t clicks = 0;
		uint64_t savedAt = 0;   // unix time, 0 if unknown
		size_t bytes = 0;       // size of the file
	};

	// Shows at most this many replays in the list. The rest are in the folder.
	constexpr size_t MAX_LIBRARY_ROWS = 300;

	// Makes text safe to put inside Markdown (names can contain *, _, [ and so on)
	std::string escapeMarkdown(std::string const& text);

	// The whole library as Markdown for a scrollable popup: newest replay first
	std::string libraryMarkdown(std::vector<LibraryEntry> entries);
}
