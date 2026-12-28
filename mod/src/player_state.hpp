#pragma once

#include <Geode/Geode.hpp>

namespace replays {
	// Where player 1 is right now. False if there is no player, or it is dead (a dead player
	// doesn't move, so its position says nothing about whether the replay is in sync).
	template <class Layer>
	bool readPlayerPosition(Layer* layer, float& x, float& y) {
		if constexpr (requires { layer->m_player1->getPositionX(); }) {
			auto player = layer->m_player1;
			if (!player) return false;

			if constexpr (requires { player->m_isDead; }) {
				if (player->m_isDead) return false;
			}

			x = player->getPositionX();
			y = player->getPositionY();
			return true;
		} else {
			return false;
		}
	}
}
