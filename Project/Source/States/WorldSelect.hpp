#pragma once

#include "State.hpp"
#include "../Game/WorldSave.hpp"

class WorldSelect : public State
{
public:
	explicit WorldSelect(bool forBestiary = false);
	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time) override {}
	void drawBefore() override;
	void drawAfter() override;
	bool blocksUpdatesBelow() const override { return true; }

	static bool openWorld(int slot, bool resume);

private:
	enum class Page { Slots, Actions, Delete, ConfirmPlay };
	Page page = Page::Slots;
	std::array<std::optional<WorldSave::Summary>, WorldSave::slotCount> summaries;
	std::array<bool, WorldSave::slotCount> occupied{};
	bool forBestiary;
	bool failed = false;
	int slot = 1;
	int option = 0;
};
