#include <Geode/modify/LevelAreaInnerLayer.hpp>
#include <algorithm>
#include <map>
#include <vector>
#include "replay_button.hpp"

using namespace geode::prelude;

namespace {
	constexpr float BUTTON_SIZE = 26.f;
	constexpr float OFFSET_X = 34.f;      // from the info button, to its right
	constexpr int FIRST_TOWER_LEVEL = 5001;
	constexpr int LAST_TOWER_LEVEL = 5099;

	void collectItems(CCNode* node, std::vector<CCMenuItemSpriteExtra*>& out) {
		if (!node) return;
		if (auto item = typeinfo_cast<CCMenuItemSpriteExtra*>(node)) out.push_back(item);
		if (auto children = node->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) collectItems(child, out);
		}
	}

	// The game's own list of built-in levels. The signature differs between versions.
	template <class Tools = LevelTools>
	GJGameLevel* towerLevel(int id) {
		if constexpr (requires { Tools::getLevel(id, false); }) return Tools::getLevel(id, false);
		else if constexpr (requires { Tools::getLevel(id); }) return Tools::getLevel(id);
		else return nullptr;
	}

	// Opens a level through the tower's own door code
	template <class Layer>
	void useDoor(Layer* layer, CCMenuItemSpriteExtra* door) {
		if constexpr (requires { layer->onDoor(door); }) layer->onDoor(door);
	}
}

// The tower's doors are buttons that carry their level ID. Each door gets a replay button next to
// its info button. Everything the tower contains is written to the log, so if a door is not found
// the log shows what the tower really looks like.
class $modify(ReplayTower, LevelAreaInnerLayer) {
	bool init(bool returning) {
		if (!LevelAreaInnerLayer::init(returning)) return false;

		std::vector<CCMenuItemSpriteExtra*> items;
		collectItems(this, items);

		// Buttons that share an ID: the biggest is the door, the smallest is the info button
		std::map<int, std::vector<CCMenuItemSpriteExtra*>> byLevel;
		for (auto item : items) {
			CCSize size = item->getContentSize();
			log::debug("Level Replays: tower button tag={} size={}x{} at ({}, {})",
				item->getTag(), size.width, size.height, item->getPositionX(), item->getPositionY());

			int tag = item->getTag();
			if (tag >= FIRST_TOWER_LEVEL && tag <= LAST_TOWER_LEVEL) byLevel[tag].push_back(item);
		}
		if (byLevel.empty()) log::debug("Level Replays: no tower doors found");

		for (auto& [id, group] : byLevel) {
			auto level = towerLevel(id);
			if (!level) continue;

			auto byWidth = [](CCMenuItemSpriteExtra* a, CCMenuItemSpriteExtra* b) {
				return a->getContentSize().width < b->getContentSize().width;
			};
			auto door = *std::max_element(group.begin(), group.end(), byWidth);
			auto info = *std::min_element(group.begin(), group.end(), byWidth);

			Ref<CCMenuItemSpriteExtra> keepDoor = door;
			// The layer owns the button, so it is still there whenever the button is tapped
			auto button = replays::createButton(level, [this, keepDoor]() { useDoor(this, keepDoor); }, BUTTON_SIZE);
			if (!button) continue;

			// Next to the info button (or to the door, if there is no separate info button)
			auto anchor = (info != door) ? info : door;
			if (!anchor->getParent()) continue;
			button->setPosition({anchor->getPositionX() + OFFSET_X, anchor->getPositionY()});
			anchor->getParent()->addChild(button);
		}
		return true;
	}
};
