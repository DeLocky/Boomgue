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
	void drawOverlay(sf::RenderTarget& target) override;
	bool saveProgress() override;

private:
	int slot;
	World world;
	std::size_t visitedDepthCount;
	int bannerDepth = 0;
	sf::Time descentBanner;
	float upgradeHintPhase = 0.f;
	int previousUpgradePoints = 0;
	bool gameOverShown = false;
};
