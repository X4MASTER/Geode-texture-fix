#include <Geode/Geode.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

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

// ---------------------------------------------------------------------------
// Texture Loader's big "Textures" button breaks the settings menu layout.
// It is removed from the menu, the other buttons move back into place, and a small
// three-dot button under "Parental" swaps Parental with a purple Textures button.
// ---------------------------------------------------------------------------

static CCLabelBMFont* findLabelCI(CCNode* node, std::string_view lower) {
	if (!node) return nullptr;
	if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
		if (normalize(label->getString()) == lower) return label;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findLabelCI(child, lower)) return found;
	}
	return nullptr;
}

static CCMenuItem* findItemWithLabel(CCNode* node, std::string_view lower) {
	if (!node) return nullptr;
	if (auto item = typeinfo_cast<CCMenuItem*>(node)) {
		if (findLabelCI(item, lower)) return item;
	}
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (auto found = findItemWithLabel(child, lower)) return found;
	}
	return nullptr;
}

static bool hasNodeWithID(CCNode* node, std::string const& id) {
	if (!node) return false;
	if (node->getID() == id) return true;
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		if (hasNodeWithID(child, id)) return true;
	}
	return false;
}

static void tintScale9(CCNode* node, ccColor3B color) {
	if (!node) return;
	if (auto bg = typeinfo_cast<CCScale9Sprite*>(node)) bg->setColor(color);
	for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
		tintScale9(child, color);
	}
}

static void setupTexturesSwap(OptionsLayer* layer) {
	auto menuID = "textures-swap-menu"_spr;
	if (hasNodeWithID(layer, menuID)) return;

	// Texture Loader's button (by its text, or by its ID)
	CCMenuItem* original = findItemWithLabel(layer, "textures");
	if (!original) return;

	auto oldMenu = typeinfo_cast<CCMenu*>(original->getParent());
	if (!oldMenu || !oldMenu->getParent()) return;

	auto parental = findItemWithLabel(oldMenu, "parental");
	if (!parental || parental == original) return;

	// Take the original button out of the menu, but keep it: the new button triggers it
	Ref<CCMenuItem> keep = original;
	int prio = oldMenu->getTouchPriority();
	original->removeFromParentAndCleanup(false);

	// Put the remaining buttons back where they belong
	if (oldMenu->getLayout()) {
		oldMenu->updateLayout();
	} else {
		std::vector<float> ys;
		for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
			if (typeinfo_cast<CCMenuItem*>(child)) {
				float y = child->getPositionY();
				bool known = false;
				for (auto v : ys) if (std::abs(v - y) < 1.f) known = true;
				if (!known) ys.push_back(y);
			}
		}
		if (ys.size() >= 2) {
			std::sort(ys.begin(), ys.end(), std::greater<float>());
			float shift = (ys[0] - ys[1]) * 0.5f; // half a row
			for (auto child : CCArrayExt<CCNode*>(oldMenu->getChildren())) {
				child->setPositionY(child->getPositionY() - shift);
			}
		}
	}

	// Our own menu, placed exactly over the old one, so layout updates can't move our buttons
	auto menu = CCMenu::create();
	menu->setID(menuID);
	menu->setContentSize(oldMenu->getContentSize());
	menu->setAnchorPoint(oldMenu->getAnchorPoint());
	menu->ignoreAnchorPointForPosition(oldMenu->isIgnoreAnchorPointForPosition());
	menu->setPosition(oldMenu->getPosition());
	menu->setScale(oldMenu->getScale());
	oldMenu->getParent()->addChild(menu, oldMenu->getZOrder() + 1);
	menu->setHandlerPriority(prio);

	// Purple Textures button, same size and text size as the Parental button
	CCSize size = parental->getContentSize();
	if (auto extra = typeinfo_cast<CCMenuItemSpriteExtra*>(parental)) {
		if (auto img = extra->getNormalImage()) size = img->getContentSize();
	}
	float textScale = 0.8f;
	if (auto label = findLabelCI(parental, "parental")) textScale = label->getScale();

	auto texSprite = ButtonSprite::create(
		"Textures", static_cast<int>(size.width), true, "goldFont.fnt", "GJ_button_04.png", size.height, textScale
	);
	ccColor3B purple = {150, 70, 220};
	tintScale9(texSprite, purple);

	auto texButton = CCMenuItemExt::createSpriteExtra(texSprite, [keep](CCMenuItemSpriteExtra*) {
		keep->activate();
	});
	texButton->setPosition(parental->getPosition());
	texButton->setVisible(false);
	menu->addChild(texButton);

	// Three dots under the Parental button
	auto dots = CCNode::create();
	dots->setContentSize({36.f, 12.f});
	auto frame = CCSpriteFrameCache::get()->spriteFrameByName("smallDot.png");
	for (int i = 0; i < 3; i++) {
		CCNode* dot = nullptr;
		if (frame) {
			auto sprite = CCSprite::createWithSpriteFrame(frame);
			sprite->setScale(5.f / std::max(1.f, sprite->getContentSize().width));
			dot = sprite;
		} else {
			auto label = CCLabelBMFont::create(".", "bigFont.fnt");
			label->setScale(0.5f);
			dot = label;
		}
		dot->setPosition({6.f + 12.f * i, 6.f});
		dots->addChild(dot);
	}

	auto showing = std::make_shared<bool>(false);
	Ref<CCMenuItem> parentalRef = parental;
	Ref<CCMenuItemSpriteExtra> texRef = texButton;
	Ref<CCNode> dotsRef = dots;
	auto toggle = CCMenuItemExt::createSpriteExtra(dots, [showing, parentalRef, texRef, dotsRef, purple](CCMenuItemSpriteExtra*) {
		*showing = !*showing;
		parentalRef->setVisible(!*showing);
		texRef->setVisible(*showing);
		for (auto child : CCArrayExt<CCNode*>(dotsRef->getChildren())) {
			ccColor3B color = *showing ? purple : ccColor3B{255, 255, 255};
			if (auto sprite = typeinfo_cast<CCSprite*>(child)) sprite->setColor(color);
			else if (auto label = typeinfo_cast<CCLabelBMFont*>(child)) label->setColor(color);
		}
	});
	toggle->setID("textures-swap-dots"_spr);
	float parentalHeight = size.height * parental->getScaleY();
	toggle->setPosition({parental->getPositionX(), parental->getPositionY() - parentalHeight / 2.f - 5.f});
	menu->addChild(toggle);
}

class $modify(FixedOptionsLayer, OptionsLayer) {
	void customSetup() {
		OptionsLayer::customSetup();

		if (enabled("fix-menu-music-label") && !fixMenuMusicLabel(this)) {
			// Not there yet: try once more next frame
			Ref<OptionsLayer> self = this;
			queueInMainThread([self]() {
				if (enabled("fix-menu-music-label")) fixMenuMusicLabel(self);
			});
		}

		// Wait a frame so Texture Loader has added its button
		Ref<OptionsLayer> self = this;
		queueInMainThread([self]() {
			if (enabled("textures-button-swap")) setupTexturesSwap(self);
		});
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
