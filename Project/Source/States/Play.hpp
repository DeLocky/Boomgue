#pragma once

#include "State.hpp"
#include "../World/World.hpp"

class Play : public State
{
public:
	explicit Play(int slot, bool resume = false);

	void handleKeyboard(sf::Keyboard::Key key) override;
	void toggleDeveloperScreen() override;
	static void openDeveloperScreen(bool hasWorld, bool mapAvailable);
	void update(sf::Time dt) override;
	void drawBefore() override;
	void drawScene(sf::RenderTarget& target) override;
	void drawOverlay(sf::RenderTarget& target) override;
	bool canSaveProgress() const override { return world.isCombatTest() || !world.isTurnAnimating(); }
	bool saveProgress() override;

private:
	void updateCamera(sf::Time dt);
	sf::Vector2f visibleCells() const;

	int slot;
	World world;
	std::size_t visitedDepthCount;
	sf::Vector2f cameraCenter;
	float cameraScale = 1.f;
	int cameraDepth = 0;
	int bannerDepth = 0;
	sf::Time biomeBanner;
	float upgradeHintPhase = 0.f;
	int previousUpgradePoints = 0;
	bool gameOverShown = false;
};
