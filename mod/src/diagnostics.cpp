#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include "session.hpp"

using namespace geode::prelude;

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
