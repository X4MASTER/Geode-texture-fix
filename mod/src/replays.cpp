#include "replays.hpp"
#include <cctype>
#include <string>

using namespace geode::prelude;

namespace {
	constexpr uint8_t MAGIC[4] = {'L', 'R', 'P', '1'};
	constexpr size_t HEADER_SIZE = 12; // magic, level version, input count
	constexpr size_t INPUT_SIZE = 5;   // frame (4 bytes) and flags (1 byte)

	// One file per level. Online levels use their ID, levels only on this device use their name.
	std::string keyFor(GJGameLevel* level) {
		int id = level->m_levelID.value();
		if (id > 0) return std::to_string(id);

		std::string clean;
		for (char c : std::string(level->m_levelName.c_str())) {
			clean += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
		}
		return "local-" + clean;
	}

	// Geode uses its own path type, so these are left as `auto`
	auto replaysDir() {
		return Mod::get()->getSaveDir() / "replays";
	}

	auto pathFor(GJGameLevel* level) {
		return replaysDir() / (keyFor(level) + ".rpl");
	}

	void put32(std::vector<uint8_t>& out, uint32_t value) {
		for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
	}

	uint32_t get32(std::vector<uint8_t> const& in, size_t at) {
		uint32_t value = 0;
		for (int i = 0; i < 4; i++) value |= static_cast<uint32_t>(in[at + i]) << (8 * i);
		return value;
	}

	// bit 0: pressed, bit 1: player 1, bits 2-3: button
	uint8_t packFlags(replays::Input const& input) {
		return static_cast<uint8_t>((input.down ? 1 : 0) | (input.player1 ? 2 : 0) | ((input.button & 3) << 2));
	}
}

replays::Session& replays::session() {
	static Session instance;
	return instance;
}

std::optional<replays::Replay> replays::load(GJGameLevel* level) {
	if (!level) return std::nullopt;

	// A missing file is just an error result, so there is no separate "does it exist" check
	auto result = utils::file::readBinary(pathFor(level));
	if (result.isErr()) return std::nullopt;
	auto const& bytes = result.unwrap();

	if (bytes.size() < HEADER_SIZE) return std::nullopt;
	for (int i = 0; i < 4; i++) if (bytes[i] != MAGIC[i]) return std::nullopt;

	Replay replay;
	replay.levelVersion = get32(bytes, 4);
	uint32_t count = get32(bytes, 8);
	if (bytes.size() != HEADER_SIZE + static_cast<size_t>(count) * INPUT_SIZE) return std::nullopt;

	// A replay only works on the version of the level it was recorded on
	if (replay.levelVersion != static_cast<uint32_t>(level->m_levelVersion)) return std::nullopt;

	replay.inputs.reserve(count);
	for (uint32_t i = 0; i < count; i++) {
		size_t at = HEADER_SIZE + static_cast<size_t>(i) * INPUT_SIZE;
		uint8_t flags = bytes[at + 4];

		Input input;
		input.frame = get32(bytes, at);
		input.down = flags & 1;
		input.player1 = flags & 2;
		input.button = (flags >> 2) & 3;
		replay.inputs.push_back(input);
	}
	return replay;
}

bool replays::save(GJGameLevel* level, Replay const& replay) {
	if (!level) return false;

	std::vector<uint8_t> bytes;
	bytes.reserve(HEADER_SIZE + replay.inputs.size() * INPUT_SIZE);
	for (auto b : MAGIC) bytes.push_back(b);
	put32(bytes, replay.levelVersion);
	put32(bytes, static_cast<uint32_t>(replay.inputs.size()));
	for (auto const& input : replay.inputs) {
		put32(bytes, input.frame);
		bytes.push_back(packFlags(input));
	}

	// Make sure the replays folder exists (it's fine if it already does)
	auto folder = utils::file::createDirectoryAll(replaysDir());
	(void)folder;

	return utils::file::writeBinary(pathFor(level), bytes).isOk();
}

bool replays::exists(GJGameLevel* level) {
	return load(level).has_value();
}
