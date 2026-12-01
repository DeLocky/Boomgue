#pragma once
#include "State.hpp"

class Help : public State
{
public:
	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawAfter() override;
	bool blocksUpdatesBelow() const override { return true; }
};
