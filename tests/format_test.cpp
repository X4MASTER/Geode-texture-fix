// Tests for the replay file format. Run with:
//   g++ -std=c++20 -Wall -Wextra -Werror -I mod/src tests/format_test.cpp mod/src/replay_format.cpp -o format_test && ./format_test

#include "playback.hpp"
#include "replay_format.hpp"
#include <algorithm>
#include <cstdio>
#include <functional>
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
	CHECK(decoded->formatVersion == 4);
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


// ---------------------------------------------------------------------------
// Format v4: respawn markers and position samples
// ---------------------------------------------------------------------------

static void testMarkersAndSamplesRoundTrip() {
	replays::Replay replay;
	replay.levelName = "Platformer";
	replay.totalSteps = 900;
	replay.inputs = {
		{10, true, true, 2},
		replays::Input::respawnBegin(300),
		{300, true, true, 2},        // pressed by the game during the respawn
		replays::Input::respawnEnd(300),
		{420, false, true, 2},
	};
	replay.samples = {{0, 0.f, 0.f}, {60, 12.5f, -3.25f}, {120, 1e6f, 1e-6f}};

	auto decoded = replays::decode(replays::encode(replay));
	CHECK(decoded.has_value());
	if (!decoded) return;

	CHECK(decoded->inputs.size() == 5);
	CHECK(decoded->inputs[1].isRespawnBegin() && !decoded->inputs[1].isRespawnEnd());
	CHECK(decoded->inputs[3].isRespawnEnd() && !decoded->inputs[3].isRespawnBegin());
	CHECK(!decoded->inputs[0].isMarker() && !decoded->inputs[2].isMarker());

	// Markers are not clicks
	CHECK(decoded->pressCount() == 2);
	CHECK(decoded->releaseCount() == 1);
	CHECK(decoded->respawnCount() == 1);

	// Positions come back exactly (they are compared against the live game)
	CHECK(decoded->samples.size() == 3);
	if (decoded->samples.size() == 3) {
		CHECK(decoded->samples[1].frame == 60 && decoded->samples[1].x == 12.5f && decoded->samples[1].y == -3.25f);
		CHECK(decoded->samples[2].x == 1e6f && decoded->samples[2].y == 1e-6f);
	}
}

// What v1.0.x to v2.0.x wrote for level identity (LRP3): still readable, without samples
static void testVersionThreeFiles() {
	std::vector<uint8_t> bytes = {'L', 'R', 'P', '3'};
	auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) bytes.push_back(static_cast<uint8_t>(v >> (8 * i))); };
	auto putText = [&](std::string const& t) { bytes.push_back(static_cast<uint8_t>(t.size())); bytes.insert(bytes.end(), t.begin(), t.end()); };
	put32(74482);   // level ID
	put32(3);       // level type
	put32(1);       // level version
	put32(500);     // total steps
	put32(0); put32(0);   // saved at
	putText("2.2091");
	putText("Crazy");
	put32(1);       // one input
	put32(25); bytes.push_back(0x03);

	auto decoded = replays::decode(bytes);
	CHECK(decoded.has_value());
	if (!decoded) return;
	CHECK(decoded->formatVersion == 3);
	CHECK(decoded->levelID == 74482 && decoded->levelName == "Crazy");
	CHECK(decoded->inputs.size() == 1);
	CHECK(decoded->samples.empty());
}

static void testBadSamplesAreRejected() {
	replays::Replay replay;
	replay.totalSteps = 300;
	replay.samples = {{0, 0, 0}, {60, 1, 1}};
	auto good = replays::encode(replay);
	CHECK(replays::decode(good).has_value());

	// Samples out of order
	replays::Replay backwards = replay;
	backwards.samples = {{60, 1, 1}, {0, 0, 0}};
	CHECK(!replays::decode(replays::encode(backwards)).has_value());

	// A sample count far bigger than the data
	auto huge = good;
	for (int i = 1; i <= 4; i++) huge[huge.size() - 24 - 4 + (i - 1)] = 0xFF; // the count sits 24 bytes of samples from the end
	CHECK(!replays::decode(huge).has_value());

	// Data after the samples
	auto longer = good;
	longer.push_back(7);
	CHECK(!replays::decode(longer).has_value());
}

static void testLibraryShowsRespawns() {
	replays::LibraryEntry platformer;
	platformer.name = "Platformer";
	platformer.file = "9.rpl";
	platformer.respawns = 3;
	CHECK(replays::libraryMarkdown({platformer}).find("3 respawns") != std::string::npos);

	platformer.respawns = 1;
	CHECK(replays::libraryMarkdown({platformer}).find("1 respawn -") != std::string::npos);

	platformer.respawns = 0;
	CHECK(replays::libraryMarkdown({platformer}).find("respawn") == std::string::npos);
}

// ---------------------------------------------------------------------------
// Playback: respawns and the position check
// ---------------------------------------------------------------------------

using replays::Input;
using replays::Playback;
using replays::SyncState;

static void testPressDueStopsAtRespawnMarker() {
	replays::Replay replay;
	replay.inputs = {{5, true, true, 2}, Input::respawnBegin(10), Input::respawnEnd(10), {12, false, true, 2}};

	Playback playback;
	int pressed = 0;
	auto sink = [&](Input const&) { pressed++; };

	replays::pressDueInputs(playback, replay, 4, sink);
	CHECK(pressed == 0);                       // not due yet
	replays::pressDueInputs(playback, replay, 5, sink);
	CHECK(pressed == 1 && playback.next == 1 && playback.held == replays::heldBit(true, 2));

	// Far past the marker's step: it still waits for the game to respawn the player
	replays::pressDueInputs(playback, replay, 5000, sink);
	CHECK(pressed == 1 && playback.next == 1);
	CHECK(replays::respawnOverdue(playback, replay, 10 + replays::RESPAWN_GRACE_STEPS + 1));
	CHECK(!replays::respawnOverdue(playback, replay, 10 + replays::RESPAWN_GRACE_STEPS));
}

static void testRespawnAlignsTheStepCounter() {
	replays::Replay replay;
	replay.inputs = {
		{5, true, true, 2},        // pressed before the death
		{8, false, true, 2},       // released while the player was dead
		Input::respawnBegin(10),
		{10, true, true, 2},       // the game pressed it again during the respawn
		Input::respawnEnd(10),
		{12, false, true, 3},
	};
	replay.samples = {{0, 0, 0}, {60, 1, 1}, {120, 2, 2}, {180, 3, 3}};

	Playback playback;
	std::vector<Input> order;
	auto sink = [&](Input const& in) { order.push_back(in); };

	replays::pressDueInputs(playback, replay, 5, sink);
	CHECK(order.size() == 1);

	// The replay respawns 4 steps later than the recording did
	uint32_t frame = 14;
	CHECK(replays::beginRespawn(playback, replay, frame, sink));
	CHECK(frame == 10);                                  // moved back to the recorded step
	CHECK(playback.lastRespawnDrift == 4);
	CHECK(order.size() == 2 && !order[1].down);          // the release during the death was done first
	CHECK(playback.held == 0);

	replays::endRespawn(playback, replay, sink);
	CHECK(order.size() == 3 && order[2].down);           // then what the game pressed during the respawn
	CHECK(playback.held == replays::heldBit(true, 2));
	CHECK(playback.next == 5);

	// Position checks continue from the recorded step (the sample at 0 is behind us)
	CHECK(playback.nextSample == 1);

	replays::pressDueInputs(playback, replay, 12, sink);
	CHECK(order.size() == 4 && playback.held == (replays::heldBit(true, 2)) );   // button 3 was never held
}

static void testRespawnWithoutMatchingRecordingFails() {
	replays::Replay replay;
	replay.inputs = {{5, true, true, 2}, {20, false, true, 2}};   // no respawn recorded at all

	Playback playback;
	uint32_t frame = 100;
	CHECK(!replays::beginRespawn(playback, replay, frame, {}));
	CHECK(frame == 100);                                         // untouched when it fails

	// An unexpected "respawn end" is not a respawn either
	replays::Replay odd;
	odd.inputs = {Input::respawnEnd(30)};
	Playback second;
	CHECK(!replays::beginRespawn(second, odd, frame, {}));
}

static void testSyncCheck() {
	replays::Replay replay;
	replay.samples = {{60, 10.f, 5.f}, {120, 20.f, 5.f}, {180, 30.f, 5.f}, {240, 40.f, 5.f}};

	Playback playback;
	SyncState sync;

	CHECK(!replays::checkSync(playback, sync, replay, 0, 0, 0));        // no sample for step 0
	CHECK(!replays::checkSync(playback, sync, replay, 60, 10.f, 5.f));  // exact match
	CHECK(sync.checked == 1 && !sync.lost);
	CHECK(!replays::checkSync(playback, sync, replay, 120, 20.5f, 5.f)); // small difference: fine
	CHECK(!sync.lost);

	// Skipping ahead past a sample is fine: it is simply passed
	CHECK(replays::checkSync(playback, sync, replay, 240, 44.f, 5.f));   // 4 units off: lost, reported once
	CHECK(sync.lost && sync.lostFrame == 240 && sync.lostDistance > 3.9f && sync.lostDistance < 4.1f);
	CHECK(sync.worstDistance == sync.lostDistance);

	replays::Replay again = replay;
	again.samples.push_back({300, 50.f, 5.f});
	CHECK(!replays::checkSync(playback, sync, again, 300, 90.f, 5.f));   // already lost: not reported again
	CHECK(sync.lostFrame == 240);
}

// ---------------------------------------------------------------------------
// A tiny platformer to prove the respawn handling.
//
// The player runs right (1 unit per step). A trap at x = 80 kills it unless a jump is active
// at that moment, and the jump only counts if pressed within 2 steps of reaching it. The
// checkpoint is at x = 50. Dying takes `delay` steps before the respawn (as in the real game,
// where the delay is time-based and varies slightly between two runs). The game itself
// re-presses the held direction during the respawn, exactly as a held finger would.
// ---------------------------------------------------------------------------

namespace {
	constexpr uint8_t JUMP = 1;
	constexpr uint8_t RIGHT = 2;

	struct Toy {
		float x = 0;
		float checkpoint = 0;
		bool right = false;
		int jumpLeft = 0;
		bool alive = true;
		int deadFor = 0;
		int deaths = 0;
		bool done = false;

		void press(Input const& in) {
			if (in.button == RIGHT) right = in.down;
			else if (in.button == JUMP && in.down) jumpLeft = 2;
		}

		// One step of the world. True if the player just died.
		bool physics() {
			if (!alive) {
				if (deadFor > 0) deadFor--;
				return false;
			}
			if (right) x += 1;
			if (x >= 50) checkpoint = 50;

			bool died = false;
			if (x == 80 && jumpLeft == 0) {
				alive = false;
				died = true;
				deaths++;
			}
			if (jumpLeft > 0) jumpLeft--;
			if (x >= 120) done = true;
			return died;
		}

		void reset() {
			x = checkpoint;
			right = false;
			jumpLeft = 0;
			alive = true;
		}
	};

	struct Recorded {
		replays::Replay replay;
		float finalX = 0;
		uint32_t finalFrame = 0;
		int deaths = 0;
	};

	// The first attempt dies at the trap, the player respawns at the checkpoint and gets it right
	Recorded recordRun(int respawnDelay) {
		Toy toy;
		Recorded out;
		uint32_t frame = 0;
		bool fingerDown = false;

		auto handle = [&](bool down, uint8_t button) {
			Input in{frame, down, true, button};
			out.replay.inputs.push_back(in);
			toy.press(in);
		};

		while (!toy.done && frame < 5000) {
			if (frame == 0) { fingerDown = true; handle(true, RIGHT); }
			if (toy.alive && toy.deaths >= 1 && toy.x == 79 && toy.jumpLeft == 0) handle(true, JUMP);

			if (toy.physics()) toy.deadFor = respawnDelay;
			if (frame % replays::SAMPLE_INTERVAL == 0 && toy.alive) out.replay.samples.push_back({frame, toy.x, 0});
			frame++;

			if (!toy.alive && toy.deadFor == 0) {
				out.replay.inputs.push_back(Input::respawnBegin(frame));
				toy.reset();
				if (fingerDown) handle(true, RIGHT);       // the game re-applies the held button
				out.replay.inputs.push_back(Input::respawnEnd(frame));
			}
		}

		out.replay.totalSteps = frame;
		out.finalX = toy.x;
		out.finalFrame = frame;
		out.deaths = toy.deaths;
		return out;
	}

	struct Watched {
		bool finished = false;
		bool failed = false;        // the replay had no matching respawn
		float finalX = 0;
		uint32_t finalFrame = 0;
		int deaths = 0;
		SyncState sync;
		int64_t drift = 0;
	};

	// aligned = how v2.1.0 plays platformer replays. Not aligned = how earlier versions did: step
	// numbers just keep counting, and the held direction is pressed again after a respawn.
	Watched watchRun(replays::Replay const& replay, int respawnDelay, bool aligned) {
		Toy toy;
		Watched out;
		Playback playback;
		uint32_t frame = 0;
		auto sink = [&](Input const& in) { toy.press(in); };

		while (!toy.done && frame < 5000) {
			if (aligned) {
				replays::pressDueInputs(playback, replay, frame, sink);
			} else {
				while (playback.next < replay.inputs.size() && replay.inputs[playback.next].frame <= frame) {
					auto const& in = replay.inputs[playback.next++];
					if (!in.isMarker()) replays::applyInput(playback, in, sink);
				}
			}

			if (toy.physics()) toy.deadFor = respawnDelay;
			if (aligned && frame % replays::SAMPLE_INTERVAL == 0 && toy.alive) {
				replays::checkSync(playback, out.sync, replay, frame, toy.x, 0);
			}
			frame++;

			if (!toy.alive && toy.deadFor == 0) {
				if (aligned) {
					if (!replays::beginRespawn(playback, replay, frame, sink)) { out.failed = true; break; }
					toy.reset();
					replays::endRespawn(playback, replay, sink);
				} else {
					toy.reset();
					if (playback.held & replays::heldBit(true, RIGHT)) toy.right = true;
				}
			}
		}

		out.finished = toy.done;
		out.finalX = toy.x;
		out.finalFrame = frame;
		out.deaths = toy.deaths;
		out.drift = playback.lastRespawnDrift;
		return out;
	}
}

static void testRecordedPlatformerRunIsValid() {
	auto run = recordRun(100);
	CHECK(run.deaths == 1);
	CHECK(run.finalX >= 120);
	CHECK(run.replay.respawnCount() == 1);
	CHECK(replays::decode(replays::encode(run.replay)).has_value());   // what is saved can be loaded
}

static void testPlatformerReplayKeepsUpWhenTheRespawnIsLate() {
	auto run = recordRun(100);
	for (int delay : {100, 103, 97, 110, 90}) {
		auto watched = watchRun(run.replay, delay, true);
		CHECK(!watched.failed);
		CHECK(watched.finished);
		CHECK(watched.deaths == 1);                         // only the recorded death
		CHECK(watched.finalFrame == run.finalFrame);        // finishes on the recorded step
		CHECK(watched.finalX == run.finalX);
		CHECK(!watched.sync.lost);
		CHECK(watched.sync.checked > 0);
		CHECK(watched.drift == delay - 100);                // the drift is measured and reported
	}
}

// The same replays played the old way: this is why platformers always desynced
static void testOldPlatformerPlaybackDesyncs() {
	auto run = recordRun(100);

	auto control = watchRun(run.replay, 100, false);        // identical respawn timing: fine
	CHECK(control.finished && control.deaths == 1);

	for (int delay : {97, 103}) {
		auto watched = watchRun(run.replay, delay, false);
		CHECK(watched.deaths != 1 || !watched.finished);    // a few steps of drift ruins the jump
	}
}

static void testMissingRespawnIsReportedNotIgnored() {
	auto run = recordRun(100);

	// Remove the respawn markers: the replay cannot know a respawn was expected
	replays::Replay stripped = run.replay;
	stripped.inputs.erase(std::remove_if(stripped.inputs.begin(), stripped.inputs.end(),
		[](Input const& in) { return in.isMarker(); }), stripped.inputs.end());

	auto watched = watchRun(stripped, 100, true);
	CHECK(watched.failed);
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
	testMarkersAndSamplesRoundTrip();
	testVersionThreeFiles();
	testBadSamplesAreRejected();
	testLibraryShowsRespawns();
	testPressDueStopsAtRespawnMarker();
	testRespawnAlignsTheStepCounter();
	testRespawnWithoutMatchingRecordingFails();
	testSyncCheck();
	testRecordedPlatformerRunIsValid();
	testPlatformerReplayKeepsUpWhenTheRespawnIsLate();
	testOldPlatformerPlaybackDesyncs();
	testMissingRespawnIsReportedNotIgnored();

	if (failures == 0) std::printf("All tests passed\n");
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
