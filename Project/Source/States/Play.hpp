#pragma once

#include "State.hpp"
#include "../World/World.hpp"

class Play : public State
{
public:
	explicit Play(int slot, bool resume = false);

	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawBefore() override;
	bool saveProgress() override;

private:
	int slot;
	World world;
	bool gameOverShown = false;
};
