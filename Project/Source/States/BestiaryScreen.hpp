#pragma once

#include "State.hpp"

class BestiaryScreen : public State
{
public:
	explicit BestiaryScreen(int slot) : slot(slot) {}
	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time) override {}
	void drawAfter() override;
	bool blocksUpdatesBelow() const override { return true; }

private:
	int slot;
	int selected = 0;
};
