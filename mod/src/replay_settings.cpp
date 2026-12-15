#include <Geode/loader/Setting.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <string>
#include "replay_store.hpp"

using namespace geode::prelude;

namespace {
	void openFolderOrComplain() {
		if (!replays::openReplayFolder()) {
			Notification::create("Could not open the replay folder", NotificationIcon::Error)->show();
		}
	}

	// A popup with a title, a scrollable list and two buttons. MDPopup is Geode's Markdown popup;
	// its signature differs between versions, so the old alert is the fallback.
	template <class Markdown = MDPopup>
	void showLibrary() {
		auto text = replays::librarySummary();
		auto onClick = [](bool openFolder) {
			if (openFolder) openFolderOrComplain();
		};

		if constexpr (requires { Markdown::create("Replay Library", text, "Close", "Open folder", onClick); }) {
			Markdown::create("Replay Library", text, "Close", "Open folder", onClick)->show();
		} else {
			createQuickPopup(
				"Replay Library", text, "Close", "Open folder",
				[](FLAlertLayer*, bool openFolder) {
					if (openFolder) openFolderOrComplain();
				}
			);
		}
	}
}

$on_mod(Loaded) {
	ButtonSettingPressedEvent(Mod::get(), "replay-library").listen([](auto buttonKey) {
		if (buttonKey != "open") return;
		showLibrary();
	}).leak();
}
