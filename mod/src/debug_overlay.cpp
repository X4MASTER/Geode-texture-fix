#include "debug_overlay.hpp"
#include "replay_store.hpp"
#include "session.hpp"
#include <algorithm>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace {
	constexpr float PANEL_WIDTH = 235.f;
	constexpr float MARGIN = 6.f;
	constexpr float LINE_HEIGHT = 11.f;
	constexpr float TEXT_SCALE = 0.45f;
	constexpr float REFRESH_TIME = 0.1f; // seconds between updates of the live numbers
	constexpr int Z_ORDER = 1000;
	constexpr int LIVE_LINES = 5;

	std::string overlayID() {
		static auto const id = "replay-debug-overlay"_spr;
		return id;
	}

	std::string dateText(uint64_t unixTime) {
		if (unixTime == 0) return "unknown";

		std::time_t time = static_cast<std::time_t>(unixTime);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &time);
#else
		localtime_r(&time, &local);
#endif
		char buffer[32];
		std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local);
		return buffer;
	}

	char const* buttonName(int button) {
		switch (button) {
			case 1: return "jump";
			case 2: return "left";
			case 3: return "right";
			default: return "button";
		}
	}

	// "P1 jump, P2 jump" for the buttons the replay is holding right now
	std::string heldText(uint32_t held) {
		std::string out;
		for (int player = 0; player < 2; player++) {
			for (int button = 0; button < 4; button++) {
				if (!(held & (1u << (player * 4 + button)))) continue;
				if (!out.empty()) out += ", ";
				// The game's raw player flag is opposite the P1/P2 labels shown in the overlay.
				out += replays::strf("P%d %s", 2 - player, buttonName(button));
			}
		}
		return out.empty() ? "nothing" : out;
	}

	// The information panel. The top half never changes; the bottom lines follow the replay.
	class DebugOverlay : public CCNode {
	public:
		static DebugOverlay* create(GJGameLevel* level) {
			auto ret = new DebugOverlay();
			if (ret->setup(level)) {
				ret->autorelease();
				return ret;
			}
			delete ret;
			return nullptr;
		}

	private:
		std::vector<CCLabelBMFont*> m_liveLabels;
		size_t m_totalPresses = 0;
		float m_sinceRefresh = 0.f;

		bool setup(GJGameLevel* level) {
			if (!CCNode::init()) return false;

			auto const& replay = replays::session().replay;
			m_totalPresses = replay.pressCount();

			ccColor3B const gold{255, 215, 80};
			ccColor3B const white{255, 255, 255};
			ccColor3B const cyan{120, 230, 255};
			ccColor3B const warning{255, 130, 90};

			std::string currentVersion = Loader::get()->getGameVersion();
			bool versionDiffers = !replay.gameVersion.empty() && replay.gameVersion != currentVersion;
			size_t releases = replay.inputs.size() - m_totalPresses;
			double seconds = replay.seconds();
			double cps = seconds > 0 ? m_totalPresses / seconds : 0.0;

			std::vector<std::pair<std::string, ccColor3B>> lines = {
				{"REPLAY DEBUG  </>", gold},
				{replays::strf("Name: %s", replay.levelName.empty() ? "unknown" : replay.levelName.c_str()), white},
				{replays::strf("Level ID: %d", level->m_levelID.value()), white},
				{replays::strf("File: %s (%.1f KB, format v%d)", replays::fileName(level).c_str(),
					replay.fileSize / 1024.0, static_cast<int>(replay.formatVersion)), white},
				{replays::strf("Saved: %s", dateText(replay.savedAt).c_str()), white},
				{replays::strf("Game version: %s%s",
					replay.gameVersion.empty() ? "unknown" : replay.gameVersion.c_str(),
					versionDiffers ? " (different from now!)" : ""), versionDiffers ? warning : white},
				{replays::strf("Length: %s (%u steps)", replays::formatDuration(seconds).c_str(), replay.totalSteps), white},
				{replays::strf("Inputs: %zu (%zu presses, %zu releases)", replay.inputs.size(), m_totalPresses, releases), white},
				{replays::strf("Average: %.1f clicks per second", cps), white},
			};
			for (int i = 0; i < LIVE_LINES; i++) lines.push_back({"", cyan});

			size_t liveStart = lines.size() - LIVE_LINES;
			float height = lines.size() * LINE_HEIGHT + 8.f;
			auto winSize = CCDirector::get()->getWinSize();

			auto background = CCLayerColor::create({0, 0, 0, 150}, PANEL_WIDTH, height);
			background->setPosition({MARGIN, winSize.height - MARGIN - height});
			this->addChild(background);

			float y = winSize.height - MARGIN - 4.f;
			for (size_t i = 0; i < lines.size(); i++) {
				auto label = CCLabelBMFont::create(lines[i].first.c_str(), "chatFont.fnt");
				label->setScale(TEXT_SCALE);
				label->setAnchorPoint({0.f, 1.f});
				label->setPosition({MARGIN + 5.f, y});
				label->setColor(lines[i].second);
				this->addChild(label, 1);
				if (i >= liveStart) m_liveLabels.push_back(label);
				y -= LINE_HEIGHT;
			}

			this->scheduleUpdate();
			this->refresh();
			return true;
		}

		void update(float dt) override {
			m_sinceRefresh += dt;
			if (m_sinceRefresh < REFRESH_TIME) return;
			m_sinceRefresh = 0.f;
			this->refresh();
		}

		void refresh() {
			auto& s = replays::session();
			auto const& replay = s.replay;

			uint32_t total = replay.totalSteps;
			double percent = total > 0 ? std::min(100.0, 100.0 * s.frame / total) : 0.0;

			std::string next = "none left";
			if (s.next < replay.inputs.size()) {
				uint32_t at = replay.inputs[s.next].frame;
				next = replays::strf("step %u (in %u)", at, at > s.frame ? at - s.frame : 0u);
			}

			m_liveLabels[0]->setString(replays::strf("Step: %u / %u (%.1f%%)", s.frame, total, percent).c_str());
			m_liveLabels[1]->setString(replays::strf("Time: %s / %s",
				replays::formatDuration(s.frame / replays::STEPS_PER_SECOND).c_str(),
				replays::formatDuration(replay.seconds()).c_str()).c_str());
			m_liveLabels[2]->setString(replays::strf("Clicks: %zu / %zu", s.pressesPlayed, m_totalPresses).c_str());
			m_liveLabels[3]->setString(replays::strf("Next input: %s", next.c_str()).c_str());
			m_liveLabels[4]->setString(replays::strf("Holding: %s", heldText(s.held).c_str()).c_str());
		}
	};
}

void replays::overlay::show(PlayLayer* layer) {
	if (!layer || layer->getChildByID(overlayID())) return;

	auto overlay = DebugOverlay::create(layer->m_level);
	if (!overlay) return;

	overlay->setID(overlayID());
	layer->addChild(overlay, Z_ORDER);
}

void replays::overlay::hide(PlayLayer* layer) {
	if (!layer) return;
	if (auto overlay = layer->getChildByID(overlayID())) overlay->removeFromParent();
}
