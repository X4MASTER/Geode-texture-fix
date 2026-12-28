#include "replay_control.hpp"
#include "session.hpp"

using namespace geode::prelude;

namespace {
	// Leaving the level in the middle of the game's own update could break things,
	// so it is done a moment later.
	void quitLater(PlayLayer* layer) {
		Ref<PlayLayer> keep = layer;
		queueInMainThread([keep]() { keep->onQuit(); });
	}
}

void replays::endReplay(PlayLayer* layer, char const* message, NotificationIcon icon) {
	auto& s = session();
	s.playing = false;
	s.resetPlaybackSpeed();
	Notification::create(message, icon)->show();
	quitLater(layer);
}

replays::InputSink replays::makeSink(GJBaseGameLayer* layer) {
	return [layer](Input const& input) {
		if (input.isMarker()) return;

		auto& s = session();
		s.injecting = true;
		layer->handleButton(input.down, input.button, input.player1);
		s.injecting = false;
	};
}

void replays::reportDesync(PlayLayer* layer, uint32_t frame, float distance) {
	std::string when = formatDuration(frame / STEPS_PER_SECOND);
	std::string message = distance > 0.f
		? strf("Replay out of sync at %s (%.1f units off)", when.c_str(), distance)
		: strf("Replay out of sync at %s", when.c_str());

	log::warn("Level Replays: {}", message);

	if (enabled("stop-on-desync")) {
		endReplay(layer, (message + ". Stopped.").c_str(), NotificationIcon::Error);
		return;
	}
	Notification::create(message, NotificationIcon::Warning, 4.f)->show();
}
