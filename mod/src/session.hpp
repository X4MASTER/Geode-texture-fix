#pragma once

#include <Geode/Geode.hpp>
#include <chrono>
#include <vector>
#include "playback.hpp"
#include "replay_format.hpp"

namespace replays {
	// Everything the hooks share while a level is open
	struct Session {
		// ---- Watching a replay
		Replay replay;
		bool armed = false;              // a replay was started from a menu, and the level is about to open
		std::chrono::steady_clock::time_point armedAt;
		int armedLevelID = 0;
		int armedLevelType = 0;
		uint32_t armedLevelVersion = 0;
		std::string armedLevelName;
		bool playing = false;            // a replay is running in the current level
		bool injecting = false;          // we are pressing a button ourselves
		size_t speedIndex = 1;
		Playback play;                   // how far the replay has got (next input, buttons held, ...)
		SyncState sync;                  // does the player still match the recording?
		bool debug = false;              // show the debug overlay

		// ---- Recording
		bool recording = false;
		bool recordingOverflowed = false;
		std::vector<Input> recorded;
		std::vector<Sample> recordedSamples;

		// Adds one input to the recording. False if the recording is full.
		bool record(Input const& input) {
			if (recorded.size() >= MAX_REPLAY_INPUTS) {
				recordingOverflowed = true;
				return false;
			}
			recorded.push_back(input);
			return true;
		}

		// Physics steps since the attempt started
		uint32_t frame = 0;

		// Called by the menu buttons right before they open the level
		void arm(GJGameLevel* level) {
			armed = level != nullptr;
			if (!level) return;

			armedAt = std::chrono::steady_clock::now();
			armedLevelID = level->m_levelID.value();
			armedLevelType = static_cast<int>(level->m_levelType);
			armedLevelVersion = static_cast<uint32_t>(level->m_levelVersion);
			armedLevelName = level->m_levelName.c_str();
		}

		// The level consumes only a recent replay request for itself, not another level's.
		bool takeArmed(GJGameLevel* level) {
			constexpr auto window = std::chrono::seconds(10);
			bool valid = false;
			if (armed && level && std::chrono::steady_clock::now() - armedAt < window) {
				valid = level->m_levelID.value() == armedLevelID
					&& static_cast<int>(level->m_levelType) == armedLevelType;

				// Online levels keep their stable ID/type across scene loading. Local levels
				// have no stable ID, so require name/version too.
				if (armedLevelID <= 0) {
					valid = valid
						&& static_cast<uint32_t>(level->m_levelVersion) == armedLevelVersion
						&& level->m_levelName.c_str() == armedLevelName;
				}
			}
			armed = false;
			return valid;
		}

		// Called at the start of every attempt
		void beginAttempt() {
			frame = 0;
			play.restart();
			sync = SyncState();
			injecting = false;
			recorded.clear();
			recordedSamples.clear();
			recordingOverflowed = false;
		}

		void resetPlaybackSpeed() {
			speedIndex = 1;
		}

		float playbackSpeed() const {
			constexpr float speeds[] = {0.5f, 1.f, 1.5f, 2.f};
			return speeds[speedIndex];
		}

		char const* playbackSpeedLabel() const {
			constexpr char const* labels[] = {"0.5x", "1x", "1.5x", "2x"};
			return labels[speedIndex];
		}

		void cyclePlaybackSpeed() {
			constexpr size_t speedCount = 4;
			speedIndex = (speedIndex + 1) % speedCount;
		}
	};

	Session& session();

	// Is the setting with this key turned on?
	bool enabled(char const* setting);
}
