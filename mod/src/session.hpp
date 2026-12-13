#pragma once

#include <Geode/Geode.hpp>
#include <chrono>
#include <vector>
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
		float schedulerScale = 1.f;
		size_t speedIndex = 1;
		size_t next = 0;                 // index of the next input to press
		size_t pressesPlayed = 0;        // presses done so far
		uint32_t held = 0;               // buttons being held: bits 0-3 player 1, bits 4-7 player 2
		bool debug = false;              // show the debug overlay

		// ---- Recording
		bool recording = false;
		bool recordingOverflowed = false;
		bool restartFromStart = false;   // the next reset is a full restart, not a checkpoint respawn
		std::vector<Input> recorded;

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
			next = 0;
			pressesPlayed = 0;
			held = 0;
			injecting = false;
			recorded.clear();
			recordingOverflowed = false;
		}

		void startPlaybackClock() {
			auto scheduler = cocos2d::CCDirector::get()->getScheduler();
			schedulerScale = scheduler->getTimeScale();
			speedIndex = 1;
		}

		float playbackSpeed() const {
			constexpr float speeds[] = {0.5f, 1.f, 1.5f, 2.f};
			return speeds[speedIndex];
		}

		void cyclePlaybackSpeed() {
			constexpr float speeds[] = {0.5f, 1.f, 1.5f, 2.f};
			speedIndex = (speedIndex + 1) % (sizeof(speeds) / sizeof(speeds[0]));
			cocos2d::CCDirector::get()->getScheduler()->setTimeScale(schedulerScale * speeds[speedIndex]);
		}

		void restorePlaybackClock() {
			cocos2d::CCDirector::get()->getScheduler()->setTimeScale(schedulerScale);
			speedIndex = 1;
		}
	};

	Session& session();

	// Is the setting with this key turned on?
	bool enabled(char const* setting);

	// Which bit of Session::held belongs to this button
	inline uint32_t heldBit(bool player1, uint8_t button) {
		return 1u << ((player1 ? 0 : 4) + (button & 3));
	}
}
