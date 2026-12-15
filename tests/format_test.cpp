// Tests for the replay file format. Run with:
//   g++ -std=c++20 -Wall -Wextra -Werror -I mod/src tests/format_test.cpp mod/src/replay_format.cpp -o format_test && ./format_test

#include "replay_format.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

static int failures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED: %s (line %d)\n", #condition, __LINE__); \
			failures++; \
		} \
	} while (0)

static replays::Replay sample() {
	replays::Replay replay;
	replay.levelID = 74482;
	replay.levelType = 2;
	replay.levelVersion = 3;
	replay.levelName = "Crazy";
	replay.gameVersion = "2.2081";
	replay.savedAt = 1797000000ull + (1ull << 33); // needs more than 32 bits
	replay.totalSteps = 20016;
	replay.inputs = {
		{10, true, true, 1},
		{25, false, true, 1},
		{25, true, false, 1},   // same step as the release before: allowed
		{400, false, false, 1},
		{1000, true, true, 2},
		{1200, false, true, 3},
	};
	return replay;
}

static void testRoundTrip() {
	auto original = sample();
	auto bytes = replays::encode(original);
	auto decoded = replays::decode(bytes);

	CHECK(decoded.has_value());
	if (!decoded) return;
	CHECK(decoded->formatVersion == 3);
	CHECK(decoded->fileSize == bytes.size());
	CHECK(decoded->levelID == 74482);
	CHECK(decoded->levelType == 2);
	CHECK(decoded->levelVersion == 3);
	CHECK(decoded->levelName == "Crazy");
	CHECK(decoded->gameVersion == "2.2081");
	CHECK(decoded->savedAt == original.savedAt);
	CHECK(decoded->totalSteps == 20016);
	CHECK(decoded->inputs.size() == original.inputs.size());
	for (size_t i = 0; i < decoded->inputs.size() && i < original.inputs.size(); i++) {
		CHECK(decoded->inputs[i].frame == original.inputs[i].frame);
		CHECK(decoded->inputs[i].down == original.inputs[i].down);
		CHECK(decoded->inputs[i].player1 == original.inputs[i].player1);
		CHECK(decoded->inputs[i].button == original.inputs[i].button);
	}
	CHECK(decoded->pressCount() == 3);
}

static void testVersionTwoFiles() {
	std::vector<uint8_t> bytes = {
		'L', 'R', 'P', '2',
		3, 0, 0, 0,                 // level version
		20, 0, 0, 0,                // total steps
		0, 0, 0, 0, 0, 0, 0, 0,    // saved time
		0,                          // game version length
		0,                          // level name length
		0, 0, 0, 0,                 // input count
	};
	auto decoded = replays::decode(bytes);
	CHECK(decoded.has_value());
	if (decoded) {
		CHECK(decoded->formatVersion == 2);
		CHECK(decoded->levelVersion == 3);
		CHECK(decoded->totalSteps == 20);
		CHECK(decoded->levelID == 0);
		CHECK(decoded->levelType == 0);
	}
}

static void testEmptyReplay() {
	replays::Replay replay;
	replay.totalSteps = 500; // beaten without clicking
	auto decoded = replays::decode(replays::encode(replay));
	CHECK(decoded.has_value());
	if (decoded) {
		CHECK(decoded->inputs.empty());
		CHECK(decoded->totalSteps == 500);
		CHECK(decoded->pressCount() == 0);
	}
}

static void testLongNamesAreCut() {
	replays::Replay replay;
	replay.levelName = std::string(1000, 'x');
	auto decoded = replays::decode(replays::encode(replay));
	CHECK(decoded.has_value());
	if (decoded) CHECK(decoded->levelName.size() == 255);
}

// What v1.0.x wrote: "LRP1", level version, count, then (frame, flags) pairs
static void testVersionOneFiles() {
	std::vector<uint8_t> bytes = {
		'L', 'R', 'P', '1',
		7, 0, 0, 0,                 // level version 7
		2, 0, 0, 0,                 // two inputs
		50, 0, 0, 0, 0x03,          // step 50, pressed, player 1, button 0
		90, 0, 0, 0, 0x06,          // step 90, released, player 1, button 1
	};
	auto decoded = replays::decode(bytes);
	CHECK(decoded.has_value());
	if (!decoded) return;
	CHECK(decoded->formatVersion == 1);
	CHECK(decoded->levelVersion == 7);
	CHECK(decoded->inputs.size() == 2);
	CHECK(decoded->inputs[0].down && decoded->inputs[0].player1);
	CHECK(!decoded->inputs[1].down);
	CHECK(decoded->inputs[1].button == 1);
	CHECK(decoded->totalSteps == 90); // unknown length: the last click is used
	CHECK(decoded->gameVersion.empty());
	CHECK(decoded->savedAt == 0);
}

static void testBrokenFilesAreRejected() {
	auto good = replays::encode(sample());

	CHECK(!replays::decode({}).has_value());
	CHECK(!replays::decode({'L', 'R'}).has_value());
	CHECK(!replays::decode({'N', 'O', 'P', 'E', 0, 0, 0, 0}).has_value());

	// Cut off at every possible length
	for (size_t length = 0; length < good.size(); length++) {
		std::vector<uint8_t> cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length));
		CHECK(!replays::decode(cut).has_value());
	}

	// Extra data at the end
	auto longer = good;
	longer.push_back(0);
	CHECK(!replays::decode(longer).has_value());

	// An input count that is far too large must not crash or allocate gigabytes
	auto huge = replays::encode(replays::Replay{});
	huge[huge.size() - 4] = 0xFF;
	huge[huge.size() - 3] = 0xFF;
	huge[huge.size() - 2] = 0xFF;
	huge[huge.size() - 1] = 0xFF;
	CHECK(!replays::decode(huge).has_value());
}

static void testOutOfOrderInputsAreRejected() {
	replays::Replay replay;
	replay.inputs = {{100, true, true, 1}, {50, false, true, 1}};
	CHECK(!replays::decode(replays::encode(replay)).has_value());
}

static void testInvalidInputFlagsAndFramesAreRejected() {
	replays::Replay replay;
	replay.totalSteps = 10;
	replay.inputs = {{11, true, true, 1}};
	CHECK(!replays::decode(replays::encode(replay)).has_value());

	replay.inputs = {{10, true, true, 1}};
	auto bytes = replays::encode(replay);
	bytes.back() |= 0x80;
	CHECK(!replays::decode(bytes).has_value());
}

static void testExcessiveInputCountIsRejected() {
	auto bytes = replays::encode(replays::Replay{});
	constexpr uint32_t excessiveCount = 2'000'001;
	bytes[30] = static_cast<uint8_t>(excessiveCount & 0xFF);
	bytes[31] = static_cast<uint8_t>((excessiveCount >> 8) & 0xFF);
	bytes[32] = static_cast<uint8_t>((excessiveCount >> 16) & 0xFF);
	bytes[33] = static_cast<uint8_t>((excessiveCount >> 24) & 0xFF);
	CHECK(!replays::decode(bytes).has_value());
}

static void testDurations() {
	CHECK(replays::formatDuration(0) == "0:00.0");
	CHECK(replays::formatDuration(4.0) == "0:04.0");
	CHECK(replays::formatDuration(83.4) == "1:23.4");
	CHECK(replays::formatDuration(70.0) == "1:10.0");
	CHECK(replays::formatDuration(3723.4) == "1:02:03.4");
	CHECK(replays::formatDuration(-5) == "0:00.0");
	CHECK(replays::strf("%d clicks", 12) == "12 clicks");
	CHECK(replays::strf("%s", "") .empty());
}


static void testSizesAndDates() {
	CHECK(replays::formatSize(0) == "0 B");
	CHECK(replays::formatSize(512) == "512 B");
	CHECK(replays::formatSize(2048) == "2.0 KB");
	CHECK(replays::formatSize(5 * 1024 * 1024) == "5.0 MB");

	CHECK(replays::formatDate(0) == "unknown");
	// The exact text depends on the time zone, so only the shape is checked: 2026-12-12 14:03
	auto date = replays::formatDate(1797000000ull);
	CHECK(date.size() == 16);
	if (date.size() == 16) {
		CHECK(date[4] == '-' && date[7] == '-' && date[10] == ' ' && date[13] == ':');
	}
}

static void testMarkdownEscaping() {
	CHECK(replays::escapeMarkdown("plain name") == "plain name");
	CHECK(replays::escapeMarkdown("a*b_c") == "a\\*b\\_c");
	CHECK(replays::escapeMarkdown("[x](y)") == "\\[x\\](y)");
	CHECK(replays::escapeMarkdown("<b>#1</b>") == "\\<b\\>\\#1\\</b\\>");
	CHECK(replays::escapeMarkdown("back\\slash") == "back\\\\slash");
	CHECK(replays::escapeMarkdown("two\nlines") == "two lines"); // a line break would break the layout
	CHECK(replays::escapeMarkdown("").empty());
}

static replays::LibraryEntry entry(std::string name, uint64_t savedAt, size_t clicks = 10) {
	replays::LibraryEntry e;
	e.name = std::move(name);
	e.file = "1.rpl";
	e.seconds = 65.4;
	e.clicks = clicks;
	e.savedAt = savedAt;
	e.bytes = 1024;
	return e;
}

static void testEmptyLibrary() {
	auto text = replays::libraryMarkdown({});
	CHECK(text.find("No saved replays yet.") != std::string::npos);
	CHECK(text.find("Open folder") == std::string::npos); // nothing to manage yet
}

static void testLibraryOrderAndContent() {
	auto text = replays::libraryMarkdown({entry("Old Level", 100), entry("New Level", 200, 99), entry("Middle", 150)});

	// Header: count and total size
	CHECK(text.find("**3 replays** - 3.0 KB") != std::string::npos);

	// Newest first
	auto newest = text.find("**New Level**");
	auto middle = text.find("**Middle**");
	auto oldest = text.find("**Old Level**");
	CHECK(newest != std::string::npos && middle != std::string::npos && oldest != std::string::npos);
	CHECK(newest < middle && middle < oldest);

	// Each row shows the length, the clicks and the file
	CHECK(text.find("1:05.4 - 99 clicks") != std::string::npos);
	CHECK(text.find("`1.rpl`") != std::string::npos);
}

static void testLibrarySingularAndSpecialNames() {
	auto one = replays::libraryMarkdown({entry("Solo", 5)});
	CHECK(one.find("**1 replay** - 1.0 KB") != std::string::npos);
	CHECK(one.find("replays**") == std::string::npos);

	// A name full of Markdown characters is escaped, not interpreted
	auto odd = replays::libraryMarkdown({entry("**Bold** _name_ [link]", 5)});
	CHECK(odd.find("**\\*\\*Bold\\*\\* \\_name\\_ \\[link\\]**") != std::string::npos);

	// A backtick in a file name must not end the code span early
	auto file = entry("X", 5);
	file.file = "we`ird.rpl";
	CHECK(replays::libraryMarkdown({file}).find("`we'ird.rpl`") != std::string::npos);
}

static void testLibraryIsLimited() {
	std::vector<replays::LibraryEntry> many;
	for (size_t i = 0; i < replays::MAX_LIBRARY_ROWS + 25; i++) many.push_back(entry("Level " + std::to_string(i), i));

	auto text = replays::libraryMarkdown(many);
	CHECK(text.find("...and 25 more.") != std::string::npos);
	CHECK(text.find("**Level 0**") == std::string::npos); // the oldest ones are the ones left out
	CHECK(text.find("**Level " + std::to_string(replays::MAX_LIBRARY_ROWS + 24) + "**") != std::string::npos);
}

int main() {
	testRoundTrip();
	testEmptyReplay();
	testLongNamesAreCut();
	testVersionTwoFiles();
	testVersionOneFiles();
	testBrokenFilesAreRejected();
	testOutOfOrderInputsAreRejected();
	testInvalidInputFlagsAndFramesAreRejected();
	testExcessiveInputCountIsRejected();
	testDurations();
	testSizesAndDates();
	testMarkdownEscaping();
	testEmptyLibrary();
	testLibraryOrderAndContent();
	testLibrarySingularAndSpecialNames();
	testLibraryIsLimited();

	if (failures == 0) std::printf("All tests passed\n");
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
