#pragma once
#include "State.hpp"

class Help : public State
{
public:
	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawAfter() override;
	bool isRebinding() const override { return capturing; }
	bool blocksUpdatesBelow() const override { return true; }

private:
	int selected = 0;
	int first = 0;
	bool capturing = false;
	bool rejected = false;
};
