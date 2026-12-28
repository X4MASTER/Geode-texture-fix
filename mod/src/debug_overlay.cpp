#include "debug_overlay.hpp"
#include "session.hpp"
#include <Geode/loader/Mod.hpp>
#include <algorithm>
#include <climits>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
	constexpr float PANEL_WIDTH = 220.f;
	constexpr float PANEL_HEIGHT = 130.f;
	constexpr int LIVE_LINES = 7;   // lines that change while the replay plays
	constexpr float MARGIN = 8.f;
	constexpr float REFRESH_TIME = 0.1f; // seconds between updates of the live numbers
	constexpr int Z_ORDER = 1000;
	constexpr float BAR_WIDTH = PANEL_WIDTH - 20.f;

	std::string overlayID() {
		static auto const id = "replay-debug-overlay"_spr;
		return id;
	}

	// The information panel. The top half never changes; the bottom lines follow the replay.
	class DebugOverlay : public CCLayer {
	public:
		static DebugOverlay* create() {
			auto ret = new DebugOverlay();
			if (ret->setup()) {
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
		CCLayerColor* m_progress = nullptr;
		bool m_dragging = false;
		CCPoint m_dragOffset;

		bool setup() {
			if (!CCLayer::init()) return false;

			auto const& replay = replays::session().replay;
			m_totalPresses = replay.pressCount();

			auto winSize = CCDirector::get()->getWinSize();
			float x = Mod::get()->getSavedValue<float>("replay-info-x", MARGIN);
			float y = Mod::get()->getSavedValue<float>(
				"replay-info-y", winSize.height - PANEL_HEIGHT - MARGIN
			);
			x = std::clamp(x, 0.f, std::max(0.f, winSize.width - PANEL_WIDTH));
			y = std::clamp(y, 0.f, std::max(0.f, winSize.height - PANEL_HEIGHT));
			this->setContentSize({PANEL_WIDTH, PANEL_HEIGHT});
			this->setAnchorPoint({0.f, 0.f});
			this->setPosition({x, y});
			this->setTouchEnabled(true);

			auto background = CCLayerColor::create({8, 13, 23, 205}, PANEL_WIDTH, PANEL_HEIGHT);
			background->setPosition({0.f, 0.f});
			this->addChild(background);

			auto accent = CCLayerColor::create({67, 220, 132, 255}, 3.f, PANEL_HEIGHT);
			accent->setPosition({0.f, 0.f});
			this->addChild(accent, 1);

			auto header = CCLayerColor::create({18, 27, 40, 235}, PANEL_WIDTH - 3.f, 28.f);
			header->setPosition({3.f, PANEL_HEIGHT - 28.f});
			this->addChild(header, 1);

			auto title = CCLabelBMFont::create("Replay Info", "bigFont.fnt");
			title->setScale(0.42f);
			title->setAnchorPoint({0.f, 0.5f});
			title->setColor({121, 240, 165});
			title->setPosition({MARGIN + 11.f, PANEL_HEIGHT - 15.f});
			this->addChild(title, 2);

			std::string name = replay.levelName.empty() ? "Level replay" : replay.levelName;
			auto levelName = CCLabelBMFont::create(name.c_str(), "chatFont.fnt");
			levelName->setScale(0.52f);
			levelName->setAnchorPoint({0.f, 0.5f});
			levelName->setPosition({MARGIN + 11.f, PANEL_HEIGHT - 31.f});
			this->addChild(levelName, 2);

			for (int i = 0; i < LIVE_LINES; i++) {
				auto label = CCLabelBMFont::create("", "chatFont.fnt");
				label->setScale(0.48f);
				label->setAnchorPoint({0.f, 0.5f});
				label->setColor({225, 233, 241});
				label->setPosition({MARGIN + 11.f, PANEL_HEIGHT - 47.f - i * 11.f});
				this->addChild(label, 2);
				m_liveLabels.push_back(label);
			}

			auto barBackground = CCLayerColor::create({50, 61, 73, 255}, BAR_WIDTH, 4.f);
			barBackground->setAnchorPoint({0.f, 0.f});
			barBackground->setPosition({MARGIN + 11.f, 5.f});
			this->addChild(barBackground, 2);

			m_progress = CCLayerColor::create({67, 220, 132, 255}, BAR_WIDTH, 4.f);
			m_progress->setAnchorPoint({0.f, 0.f});
			m_progress->setPosition({MARGIN + 11.f, 5.f});
			this->addChild(m_progress, 3);

			this->scheduleUpdate();
			this->refresh();
			return true;
		}

		void registerWithTouchDispatcher() override {
			CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, INT_MIN + 1, true);
		}

		bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
			auto point = this->convertToNodeSpace(touch->getLocation());
			if (point.x < 0.f || point.x > PANEL_WIDTH
				|| point.y < PANEL_HEIGHT - 28.f || point.y > PANEL_HEIGHT) {
				return false;
			}

			auto parentPoint = this->getParent()->convertToNodeSpace(touch->getLocation());
			m_dragOffset = parentPoint - this->getPosition();
			m_dragging = true;
			return true;
		}

		void ccTouchMoved(CCTouch* touch, CCEvent*) override {
			if (!m_dragging) return;
			auto parentPoint = this->getParent()->convertToNodeSpace(touch->getLocation());
			auto winSize = CCDirector::get()->getWinSize();
			float x = std::clamp(parentPoint.x - m_dragOffset.x, 0.f,
				std::max(0.f, winSize.width - PANEL_WIDTH));
			float y = std::clamp(parentPoint.y - m_dragOffset.y, 0.f,
				std::max(0.f, winSize.height - PANEL_HEIGHT));
			this->setPosition({x, y});
		}

		void ccTouchEnded(CCTouch*, CCEvent*) override {
			this->finishDrag();
		}

		void ccTouchCancelled(CCTouch*, CCEvent*) override {
			this->finishDrag();
		}

		void finishDrag() {
			if (!m_dragging) return;
			m_dragging = false;
			auto mod = Mod::get();
			mod->setSavedValue("replay-info-x", this->getPositionX());
			mod->setSavedValue("replay-info-y", this->getPositionY());
			if (auto result = mod->saveData(); result.isErr()) {
				log::error("Failed to save Replay Info panel position: {}", result.unwrapErr());
			}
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
			float percent = total > 0
				? static_cast<float>(std::min(1.0, static_cast<double>(s.frame) / total))
				: 0.f;

			std::string next = "none left";
			if (s.play.next < replay.inputs.size()) {
				uint32_t at = replay.inputs[s.play.next].frame;
				next = replays::strf("step %u", at > s.frame ? at - s.frame : 0u);
			}

			m_liveLabels[0]->setString(replays::strf("%s / %s",
				replays::formatDuration(s.frame / replays::STEPS_PER_SECOND).c_str(),
				replays::formatDuration(replay.seconds()).c_str()).c_str());
			m_liveLabels[1]->setString(replays::strf("Progress: %u%%", static_cast<unsigned>(percent * 100.f)).c_str());
			m_liveLabels[2]->setString(replays::strf("Clicks: %zu / %zu", s.play.pressesPlayed, m_totalPresses).c_str());
			m_liveLabels[3]->setString(replays::strf("Next input in: %s", next.c_str()).c_str());
			m_liveLabels[4]->setString(replays::strf("Playback speed: %s", s.playbackSpeedLabel()).c_str());

			// Platformer respawns, and how far off the replay was at the last one
			size_t respawns = replay.respawnCount();
			m_liveLabels[5]->setString((respawns == 0
				? std::string("Respawns: none")
				: replays::strf("Respawns: %zu / %zu (last off by %lld steps)", s.play.respawnsPlayed, respawns,
					static_cast<long long>(s.play.lastRespawnDrift))).c_str());

			// Does the player still match the recording?
			if (replay.samples.empty()) {
				m_liveLabels[6]->setString("Sync check: not in this replay");
				m_liveLabels[6]->setColor({225, 233, 241});
			} else if (s.sync.lost) {
				m_liveLabels[6]->setString(replays::strf("Sync: LOST at %s (%.1f off)",
					replays::formatDuration(s.sync.lostFrame / replays::STEPS_PER_SECOND).c_str(), s.sync.lostDistance).c_str());
				m_liveLabels[6]->setColor({255, 130, 90});
			} else {
				m_liveLabels[6]->setString(replays::strf("Sync: ok (%zu checks)", s.sync.checked).c_str());
				m_liveLabels[6]->setColor({120, 235, 160});
			}
			m_progress->setContentSize({BAR_WIDTH * percent, 4.f});
		}
	};
}

void replays::overlay::show(PlayLayer* layer) {
	if (!layer || layer->getChildByID(overlayID())) return;

	auto overlay = DebugOverlay::create();
	if (!overlay) return;

	overlay->setID(overlayID());
	layer->addChild(overlay, Z_ORDER);
}

void replays::overlay::hide(PlayLayer* layer) {
	if (!layer) return;
	if (auto overlay = layer->getChildByID(overlayID())) overlay->removeFromParent();
}
