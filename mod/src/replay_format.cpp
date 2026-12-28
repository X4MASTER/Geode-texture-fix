#include "replay_format.hpp"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace replays {
	namespace {
		constexpr char MAGIC_V1[4] = {'L', 'R', 'P', '1'}; // first version: no extra information
		constexpr char MAGIC_V2[4] = {'L', 'R', 'P', '2'};
		constexpr char MAGIC_V3[4] = {'L', 'R', 'P', '3'};
		constexpr char MAGIC_V4[4] = {'L', 'R', 'P', '4'};   // v3 plus position samples
		constexpr size_t SAMPLE_SIZE = 12;                   // frame, x and y (4 bytes each)
		constexpr size_t INPUT_SIZE = 5;                   // frame (4 bytes) and flags (1 byte)
		constexpr size_t MAX_TEXT = 255;                   // longest name stored

		void put8(std::vector<uint8_t>& out, uint8_t value) {
			out.push_back(value);
		}

		void put32(std::vector<uint8_t>& out, uint32_t value) {
			for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
		}

		void putFloat(std::vector<uint8_t>& out, float value) {
			uint32_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			put32(out, bits);
		}

		void putText(std::vector<uint8_t>& out, std::string const& text) {
			size_t length = std::min(text.size(), MAX_TEXT);
			put8(out, static_cast<uint8_t>(length));
			out.insert(out.end(), text.begin(), text.begin() + static_cast<std::ptrdiff_t>(length));
		}

		// bit 0: pressed, bit 1: player 1, bits 2-3: button
		uint8_t packFlags(Input const& input) {
			return static_cast<uint8_t>((input.down ? 1 : 0) | (input.player1 ? 2 : 0) | ((input.button & 3) << 2));
		}

		// Reads from a byte list and remembers if it ever ran out of data
		class Reader {
		public:
			explicit Reader(std::vector<uint8_t> const& bytes) : m_bytes(bytes) {}

			bool ok() const { return m_ok; }
			size_t remaining() const { return m_bytes.size() - m_pos; }

			void skip(size_t count) {
				if (count > remaining()) { m_ok = false; return; }
				m_pos += count;
			}

			uint8_t u8() {
				if (remaining() < 1) { m_ok = false; return 0; }
				return m_bytes[m_pos++];
			}

			uint32_t u32() {
				if (remaining() < 4) { m_ok = false; return 0; }
				uint32_t value = 0;
				for (int i = 0; i < 4; i++) value |= static_cast<uint32_t>(m_bytes[m_pos + i]) << (8 * i);
				m_pos += 4;
				return value;
			}

			float f32() {
				uint32_t bits = u32();
				float value = 0;
				std::memcpy(&value, &bits, sizeof(value));
				return value;
			}

			std::string text() {
				size_t length = u8();
				if (remaining() < length) { m_ok = false; return {}; }
				std::string out(m_bytes.begin() + static_cast<std::ptrdiff_t>(m_pos),
				                m_bytes.begin() + static_cast<std::ptrdiff_t>(m_pos + length));
				m_pos += length;
				return out;
			}

		private:
			std::vector<uint8_t> const& m_bytes;
			size_t m_pos = 0;
			bool m_ok = true;
		};
	}

	size_t Replay::pressCount() const {
		return static_cast<size_t>(std::count_if(inputs.begin(), inputs.end(), [](Input const& i) { return i.down && !i.isMarker(); }));
	}

	size_t Replay::releaseCount() const {
		return static_cast<size_t>(std::count_if(inputs.begin(), inputs.end(), [](Input const& i) { return !i.down && !i.isMarker(); }));
	}

	size_t Replay::respawnCount() const {
		return static_cast<size_t>(std::count_if(inputs.begin(), inputs.end(), [](Input const& i) { return i.isRespawnBegin(); }));
	}

	std::vector<uint8_t> encode(Replay const& replay) {
		std::vector<uint8_t> out;
		out.reserve(32 + replay.inputs.size() * INPUT_SIZE);

		out.insert(out.end(), MAGIC_V4, MAGIC_V4 + 4);
		put32(out, static_cast<uint32_t>(replay.levelID));
		put32(out, static_cast<uint32_t>(replay.levelType));
		put32(out, replay.levelVersion);
		put32(out, replay.totalSteps);
		put32(out, static_cast<uint32_t>(replay.savedAt & 0xFFFFFFFFu));
		put32(out, static_cast<uint32_t>(replay.savedAt >> 32));
		putText(out, replay.gameVersion);
		putText(out, replay.levelName);

		put32(out, static_cast<uint32_t>(replay.inputs.size()));
		for (auto const& input : replay.inputs) {
			put32(out, input.frame);
			put8(out, packFlags(input));
		}

		size_t sampleCount = std::min(replay.samples.size(), MAX_SAMPLES);
		put32(out, static_cast<uint32_t>(sampleCount));
		for (size_t i = 0; i < sampleCount; i++) {
			put32(out, replay.samples[i].frame);
			putFloat(out, replay.samples[i].x);
			putFloat(out, replay.samples[i].y);
		}
		return out;
	}

	std::optional<Replay> decode(std::vector<uint8_t> const& bytes) {
		if (bytes.size() < 4) return std::nullopt;

		bool isV1 = std::memcmp(bytes.data(), MAGIC_V1, 4) == 0;
		bool isV2 = std::memcmp(bytes.data(), MAGIC_V2, 4) == 0;
		bool isV3 = std::memcmp(bytes.data(), MAGIC_V3, 4) == 0;
		bool isV4 = std::memcmp(bytes.data(), MAGIC_V4, 4) == 0;
		if (!isV1 && !isV2 && !isV3 && !isV4) return std::nullopt;

		Reader reader(bytes);
		reader.skip(4);

		Replay replay;
		replay.fileSize = bytes.size();

		if (isV3 || isV4) {
			replay.formatVersion = isV4 ? 4 : 3;
			replay.levelID = static_cast<int32_t>(reader.u32());
			replay.levelType = static_cast<int32_t>(reader.u32());
			replay.levelVersion = reader.u32();
			replay.totalSteps = reader.u32();
			uint64_t low = reader.u32();
			uint64_t high = reader.u32();
			replay.savedAt = (high << 32) | low;
			replay.gameVersion = reader.text();
			replay.levelName = reader.text();
		} else if (isV2) {
			replay.formatVersion = 2;
			replay.levelVersion = reader.u32();
			replay.totalSteps = reader.u32();
			uint64_t low = reader.u32();
			uint64_t high = reader.u32();
			replay.savedAt = (high << 32) | low;
			replay.gameVersion = reader.text();
			replay.levelName = reader.text();
		} else {
			replay.formatVersion = 1;
			replay.levelVersion = reader.u32();
		}

		uint32_t count = reader.u32();
		if (!reader.ok()) return std::nullopt;
		if (count > MAX_REPLAY_INPUTS) return std::nullopt;
		if (count > reader.remaining() / INPUT_SIZE) return std::nullopt;

		replay.inputs.reserve(count);
		uint32_t previous = 0;
		for (uint32_t i = 0; i < count; i++) {
			Input input;
			input.frame = reader.u32();
			uint8_t flags = reader.u8();
			if (flags & 0xF0) return std::nullopt;
			input.down = flags & 1;
			input.player1 = flags & 2;
			input.button = (flags >> 2) & 3;

			// Playback relies on the inputs being in order
			if (input.frame < previous) return std::nullopt;
			if (!isV1 && replay.totalSteps > 0 && input.frame > replay.totalSteps) return std::nullopt;
			previous = input.frame;
			replay.inputs.push_back(input);
		}
		if (!reader.ok()) return std::nullopt;

		if (isV4) {
			uint32_t sampleCount = reader.u32();
			if (!reader.ok()) return std::nullopt;
			if (sampleCount > MAX_SAMPLES) return std::nullopt;
			if (sampleCount > reader.remaining() / SAMPLE_SIZE) return std::nullopt;

			replay.samples.reserve(sampleCount);
			uint32_t previousSample = 0;
			for (uint32_t i = 0; i < sampleCount; i++) {
				Sample sample;
				sample.frame = reader.u32();
				sample.x = reader.f32();
				sample.y = reader.f32();

				// Playback walks through the samples in order
				if (sample.frame < previousSample) return std::nullopt;
				previousSample = sample.frame;
				replay.samples.push_back(sample);
			}
			if (!reader.ok()) return std::nullopt;
		}

		// Nothing may follow the data
		if (reader.remaining() != 0) return std::nullopt;

		// Replays from v1.0.x don't know how long they are: use the last click
		if (isV1 && !replay.inputs.empty()) replay.totalSteps = replay.inputs.back().frame;
		return replay;
	}

	std::string strf(char const* format, ...) {
		va_list args;
		va_start(args, format);
		va_list copy;
		va_copy(copy, args);
		int length = std::vsnprintf(nullptr, 0, format, copy);
		va_end(copy);

		if (length > 0) {
			std::string out(static_cast<size_t>(length) + 1, '\0');
			std::vsnprintf(out.data(), out.size(), format, args);
			out.resize(static_cast<size_t>(length));
			va_end(args);
			return out;
		}
		va_end(args);
		return {};
	}

	std::string formatDuration(double seconds) {
		if (seconds < 0) seconds = 0;
		long tenths = static_cast<long>(seconds * 10.0 + 0.5);
		long hours = tenths / 36000;
		long minutes = (tenths / 600) % 60;
		long secs = (tenths / 10) % 60;
		long tenth = tenths % 10;

		if (hours > 0) return strf("%ld:%02ld:%02ld.%ld", hours, minutes, secs, tenth);
		return strf("%ld:%02ld.%ld", minutes, secs, tenth);
	}

	std::string formatSize(size_t bytes) {
		if (bytes < 1024) return strf("%zu B", bytes);
		if (bytes < 1024 * 1024) return strf("%.1f KB", bytes / 1024.0);
		return strf("%.1f MB", bytes / (1024.0 * 1024.0));
	}

	std::string formatDate(uint64_t unixSeconds) {
		if (unixSeconds == 0) return "unknown";

		std::time_t time = static_cast<std::time_t>(unixSeconds);
		std::tm local{};
#ifdef _WIN32
		if (localtime_s(&local, &time) != 0) return "unknown";
#else
		if (!localtime_r(&time, &local)) return "unknown";
#endif
		char buffer[32];
		if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local) == 0) return "unknown";
		return buffer;
	}

	std::string escapeMarkdown(std::string const& text) {
		std::string out;
		out.reserve(text.size());
		for (char c : text) {
			// Line breaks and other control characters would break the layout
			if (static_cast<unsigned char>(c) < 0x20) {
				out += ' ';
				continue;
			}
			if (std::strchr("\\`*_[]<>#&~|", c) != nullptr) out += '\\';
			out += c;
		}
		return out;
	}

	std::string libraryMarkdown(std::vector<LibraryEntry> entries) {
		if (entries.empty()) {
			return "No saved replays yet.\n\nBeat a level in normal mode and its replay will show up here.";
		}

		// Newest first. Replays with the same date keep their order.
		std::stable_sort(entries.begin(), entries.end(), [](LibraryEntry const& a, LibraryEntry const& b) {
			return a.savedAt > b.savedAt;
		});

		size_t totalBytes = 0;
		for (auto const& entry : entries) totalBytes += entry.bytes;

		std::string out = strf("**%zu replay%s** - %s\n\n", entries.size(), entries.size() == 1 ? "" : "s", formatSize(totalBytes).c_str());
		out += "Tap **Open folder** to rename, export or delete replay files.\n\n";

		size_t shown = std::min(entries.size(), MAX_LIBRARY_ROWS);
		for (size_t i = 0; i < shown; i++) {
			auto const& entry = entries[i];

			// Inside `code`, a backtick would end the code early
			std::string file = entry.file;
			std::replace(file.begin(), file.end(), '`', '\'');

			// Platformer runs also show how often the player respawned
			std::string respawns = entry.respawns > 0
				? strf(" - %zu respawn%s", entry.respawns, entry.respawns == 1 ? "" : "s")
				: std::string();

			out += strf("**%s**  \n%s - %zu clicks%s - saved %s - `%s`\n\n",
				escapeMarkdown(entry.name).c_str(),
				formatDuration(entry.seconds).c_str(),
				entry.clicks,
				respawns.c_str(),
				formatDate(entry.savedAt).c_str(),
				file.c_str());
		}

		if (entries.size() > shown) {
			out += strf("...and %zu more. Open the folder to see all files.\n", entries.size() - shown);
		}
		return out;
	}
}
