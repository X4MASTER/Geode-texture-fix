#pragma once

#include <Geode/Geode.hpp>
#include <cctype>
#include <string>
#include <string_view>

// Small helpers shared by all the fixes.
namespace misc {
	using namespace geode::prelude;

	// Is the fix with this setting key turned on?
	inline bool enabled(char const* setting) {
		return Mod::get()->getSettingValue<bool>(setting);
	}

	// "High Graphics on Mobile" adds its own Graphics button to the settings menu
	inline bool highGraphicsLoaded() {
		return Loader::get()->isModLoaded("weebify.high-graphics-android");
	}

	// Lowercase text with line breaks turned into spaces, so "Menu\nMusic" == "menu music".
	inline std::string normalized(char const* text) {
		std::string out = text ? text : "";
		for (auto& c : out) {
			c = (c == '\n' || c == '\r') ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		return out;
	}

	// First node (depth first, starting with root itself) that matches the predicate.
	template <class Pred>
	CCNode* findNode(CCNode* root, Pred const& pred) {
		if (!root) return nullptr;
		if (pred(root)) return root;
		if (auto children = root->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				if (auto found = findNode(child, pred)) return found;
			}
		}
		return nullptr;
	}

	inline bool hasNodeWithID(CCNode* root, std::string const& id) {
		return findNode(root, [&](CCNode* node) { return node->getID() == id; }) != nullptr;
	}

	// Label whose text matches (case and line breaks ignored).
	inline CCLabelBMFont* findLabel(CCNode* root, std::string_view text) {
		return static_cast<CCLabelBMFont*>(findNode(root, [&](CCNode* node) {
			auto label = typeinfo_cast<CCLabelBMFont*>(node);
			return label && normalized(label->getString()) == text;
		}));
	}

	// Menu item (button) that contains a label with this text.
	inline CCMenuItem* findItemWithLabel(CCNode* root, std::string_view text) {
		return static_cast<CCMenuItem*>(findNode(root, [&](CCNode* node) {
			return typeinfo_cast<CCMenuItem*>(node) && findLabel(node, text);
		}));
	}
}
