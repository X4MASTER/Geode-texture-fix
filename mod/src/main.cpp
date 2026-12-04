#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include <algorithm>
#include <cctype>
#include <string>

using namespace geode::prelude;

static bool enabled(char const* setting) {
	return Mod::get()->getSettingValue<bool>(setting);
}

// ---------------------------------------------------------------------------
// Fix 1: the "Menu Music" label in the settings menu is split onto two lines
// ---------------------------------------------------------------------------

// Widest the one-line "Menu Music" label may be (in points), so it stays inside the popup
static constexpr float MAX_LABEL_WIDTH = 60.f;

static std::string normalize(std::string s) {
	for (auto& c : s) {
		if (c == '\n' || c == '\r') c = ' ';
		else c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}

static CCLabelBMFont* findMenuMusicLabel(CCNode* node) {
	if (!node) return nullptr;
	if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
		if (normalize(label->getString()) == "menu music") return label;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findMenuMusicLabel(child)) return found;
	}
	return nullptr;
}

// Replace the wrapped label with a one-line label.
static bool fixMenuMusicLabel(OptionsLayer* layer) {
	auto old = findMenuMusicLabel(layer);
	if (!old || !old->getParent()) return false;

	auto fixedID = "menu-music-label"_spr;
	if (old->getID() == fixedID) return true;

	auto fresh = CCLabelBMFont::create("Menu Music", "bigFont.fnt");
	fresh->setID(fixedID);
	fresh->setAnchorPoint(old->getAnchorPoint());
	fresh->setPosition(old->getPosition());
	fresh->setColor(old->getColor());
	fresh->setOpacity(old->getOpacity());

	float scale = old->getScale();
	float width = fresh->getContentSize().width * scale;
	if (width > MAX_LABEL_WIDTH) scale *= MAX_LABEL_WIDTH / width;
	fresh->setScale(scale);

	old->getParent()->addChild(fresh, old->getZOrder());
	old->removeFromParent();
	return true;
}

class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();
		if (!enabled("fix-menu-music-label")) return;

		if (!fixMenuMusicLabel(this)) {
			// Not there yet: try once more next frame
			Ref<OptionsLayer> self = this;
			queueInMainThread([self]() {
				if (enabled("fix-menu-music-label")) fixMenuMusicLabel(self);
			});
		}
	}
};

// ---------------------------------------------------------------------------
// Fix 2: a button that grows when pressed can end up underneath its neighbours
// ---------------------------------------------------------------------------

// While a button is held down, raise it above its siblings, and put it back on release.
class $modify(FrontPressedButton, CCMenuItemSpriteExtra) {
	struct Fields {
		int originalZ = 0;
		bool raised = false;
	};

	void selected() {
		CCMenuItemSpriteExtra::selected();

		if (!enabled("fix-pressed-buttons")) return;
		auto parent = this->getParent();
		if (!parent || m_fields->raised) return;

		int maxZ = this->getZOrder();
		for (auto child : CCArrayExt<CCNode*>(parent->getChildren())) {
			maxZ = std::max(maxZ, child->getZOrder());
		}

		m_fields->originalZ = this->getZOrder();
		m_fields->raised = true;
		this->setZOrder(maxZ + 1);
	}

	void unselected() {
		CCMenuItemSpriteExtra::unselected();

		// Always put the button back, even if the setting was turned off while it was held
		if (!m_fields->raised) return;
		m_fields->raised = false;
		if (this->getParent()) this->setZOrder(m_fields->originalZ);
	}
};

// ---------------------------------------------------------------------------
// Fix 3: Geode's rotating loading circles freeze (for example after changing tabs
// in the mod browser)
// ---------------------------------------------------------------------------

static bool effectivelyVisible(CCNode* node) {
	for (auto n = node; n; n = n->getParent()) {
		if (!n->isVisible()) return false;
	}
	return true;
}

// Restart any visible loading circle that is not spinning.
static void reviveSpinners(CCNode* node) {
	if (!node) return;

	if (auto spinner = typeinfo_cast<LoadingSpinner*>(node)) {
		if (effectivelyVisible(spinner)) {
			spinner->resumeSchedulerAndActions();
			if (auto circle = spinner->getSpinner()) {
				circle->resumeSchedulerAndActions();
				if (circle->numberOfRunningActions() == 0) {
					circle->runAction(CCRepeatForever::create(CCRotateBy::create(1.f, 360.f)));
				}
			}
		}
		return;
	}

	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		reviveSpinners(child);
	}
}

class $modify(SpinnerWatchdog, CCScheduler) {
	void update(float dt) {
		CCScheduler::update(dt);

		// Only the main scheduler, a few times per second
		auto director = CCDirector::get();
		if (!director || director->getScheduler() != this) return;

		static float timer = 0.f;
		timer += dt;
		if (timer < 0.25f) return;
		timer = 0.f;

		if (!enabled("fix-loading-spinners")) return;
		reviveSpinners(director->getRunningScene());
	}
};
