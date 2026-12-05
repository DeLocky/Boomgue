#pragma once

#include "Actor.hpp"

#include <array>

class Item;

class ActorPlayer : public Actor
{
	friend class WorldSave;
public:
	using Ptr = std::unique_ptr<ActorPlayer>;

public:
	using Actor::Actor;
	
	void attack(Actor& target) override;
	void takeDamage(int points) override;

	std::wstring getHungryState() const;
	void eatFood();

	// UNDONE:
	void setRunning(bool flag);
	bool isRunning() const;
	void run();
	//

	void revive();

	enum class Upgrade { Health, Strength, Defense };
	void recordLevel(int level);
	int upgradePoints() const;
	int upgradeRank(Upgrade upgrade) const;
	bool buyUpgrade(Upgrade upgrade);
	void resetUpgrades();
	int getArmor() const override;
	int getNoise() const;

	// daemons
	void digest();
	void rest();
	int naturalHealingTurn() const;
	bool regenerationPending() const;

	static ActorPlayer::Ptr createActor();

private:
	int highestLevel = 1;
	std::array<int, 3> upgradeRanks{};
	bool amulet = false;	// He found the amulet
	bool running = false;	// True if player is running
	int quiet = 0;			// Number of quiet turns
	int foodLeft = 0;		// Amount of food in hero's stomach
};
