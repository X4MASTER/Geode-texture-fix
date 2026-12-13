#include <Geode/loader/Setting.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include "replay_store.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
	ButtonSettingPressedEvent(Mod::get(), "replay-library").listen([](auto buttonKey) {
		if (buttonKey != "open") return;

		createQuickPopup(
			"Replay Library",
			replays::librarySummary(),
			"Close",
			"Open folder",
			[](FLAlertLayer*, bool openFolder) {
				if (openFolder && !replays::openReplayFolder()) {
					Notification::create("Could not open the replay folder", NotificationIcon::Error)->show();
				}
			}
		);
	}).leak();
}
