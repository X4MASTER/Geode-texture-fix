#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include "session.hpp"

using namespace geode::prelude;

namespace {
	bool isReplayButton(CCMenuItemSpriteExtra* item) {
		static std::string const replayButtonID = "replay-button"_spr;
		return item->getID() == replayButtonID;
	}

	void showReplayButtonDiagnostic(char const* message) {
		Notification::create(message, NotificationIcon::Info, 1.5f)->show();
	}
}

// TEMPORARY: shows whether a level opened in replay mode. Delete this file once replays work.
class $modify(ReplayDiagnostics, PlayLayer) {
	bool init(GJGameLevel* level, bool dontCreateObjects) {
		if (!PlayLayer::init(level, dontCreateObjects)) return false;

		// A moment later, once the other hooks have finished with the level
		queueInMainThread([]() {
			bool playing = replays::session().playing;
			Notification::create(
				playing ? "Replay 2/2: level opened in REPLAY mode" : "Replay 2/2: level opened as a NORMAL play",
				playing ? NotificationIcon::Success : NotificationIcon::Warning,
				3.f
			)->show();
		});
		return true;
	}
};

// TEMPORARY: shows when the replay button is pressed, to tell "the tap never arrives" apart
// from "the tap arrives but the level doesn't start".
class $modify(ReplayButtonDiagnostics, CCMenuItemSpriteExtra) {
	void selected() {
		CCMenuItemSpriteExtra::selected();
		if (isReplayButton(this)) showReplayButtonDiagnostic("Replay button: pressed");
	}

	void unselected() {
		CCMenuItemSpriteExtra::unselected();
		if (isReplayButton(this)) showReplayButtonDiagnostic("Replay button: released");
	}

	void activate() {
		if (isReplayButton(this)) showReplayButtonDiagnostic("Replay button: activated");
		CCMenuItemSpriteExtra::activate();
	}
};
