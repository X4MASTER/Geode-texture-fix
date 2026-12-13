// Tests for the replay file format. Run with:
//   g++ -std=c++20 -Wall -Wextra -Werror -I mod/src tests/format_test.cpp mod/src/replay_format.cpp -o format_test && ./format_test

#include "replay_format.hpp"
#include <cstdio>
#include <cstdlib>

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

	if (failures == 0) std::printf("All tests passed\n");
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
