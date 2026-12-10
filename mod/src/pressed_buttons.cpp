#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <algorithm>
#include "features.hpp"
#include "utils.hpp"

using namespace geode::prelude;

// A button that grows when pressed is drawn in the order it was added, so it can end up
// underneath its neighbours (for example Options under Parental). While a button is held
// down it is raised above its siblings, and put back when released.
class $modify(FrontPressedButton, CCMenuItemSpriteExtra) {
	struct Fields {
		int originalZ = 0;
		bool raised = false;
	};

	void selected() {
		CCMenuItemSpriteExtra::selected();
		misc::setDotsPressed(this, true);

		if (m_fields->raised || !misc::enabled("fix-pressed-buttons")) return;

		auto parent = this->getParent();
		auto siblings = parent ? parent->getChildren() : nullptr;
		if (!siblings) return;

		int topZ = this->getZOrder();
		for (auto sibling : CCArrayExt<CCNode*>(siblings)) {
			topZ = std::max(topZ, sibling->getZOrder());
		}

		m_fields->originalZ = this->getZOrder();
		m_fields->raised = true;
		this->setZOrder(topZ + 1);
	}

	void unselected() {
		CCMenuItemSpriteExtra::unselected();
		misc::setDotsPressed(this, false);

		// Always put the button back, even if the setting was turned off while it was held
		if (!m_fields->raised) return;
		m_fields->raised = false;
		if (this->getParent()) this->setZOrder(m_fields->originalZ);
	}
};
