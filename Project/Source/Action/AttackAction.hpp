#pragma once

#include "Action.hpp"
#include "../Utility/Direction.hpp"
#include <SFML/System/Time.hpp>

class AttackAction : public Action
{
public:
	AttackAction(Actor& target, const Direction& dir, Item* weapon = nullptr);

	bool perform(Actor& actor) override;
	void performComboStrike(Actor& actor, int strike, sf::Time animation, bool idleDefender);
	bool landedHit() const { return hit; }

	static bool swing(int level, int armor, int wplus);

private:
	Actor& target;
	Direction dir;
	Item* weapon;
	bool thrown;
	bool hit = false;
	int comboStrike = -1;
	sf::Time comboAnimation;
	bool comboIdleDefender = false;
};
