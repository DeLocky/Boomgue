#include "ActorPlayer.hpp"
#include "World.hpp"
#include "../Game/Status.hpp"
#include "../Graphics/Color.hpp"
#include "../Utility/Utility.hpp"
#include "../Action/WalkAction.hpp"

// Items
#include "Items/Potion.hpp"
#include "Items/Scroll.hpp"
#include "Items/Weapon.hpp"
#include "Items/Armor.hpp"
#include "Items/Ring.hpp"
#include "Items/Stick.hpp"

#include <iostream>
#include <algorithm> // min, max

int ActorPlayer::getNoise() const
{
	if (hasRing(Ring::Stealth))
		return 0;
	if (hasFlag(Actor::IsLevitating))
		return 2;
	constexpr int baseNoise = 6;
	return baseNoise + (getEquipment(Actor::Armor) ? 1 : 0);
}

namespace
{
	const int HungerTime	= 1300;
	const int MoreTime		= 150;
	const int StomachSize	= 2000;
	const int StarveTime	= 850;

	const Actor::Stats InitStats = { 0, 1, 10, "1x4", 12, 12, 16, 16 };
}

void ActorPlayer::attack(Actor& target)
{
	running = false;
	quiet = 0;

	Actor::attack(target);
}

void ActorPlayer::takeDamage(int points)
{
	running = false;
	quiet = 0;

	auto& world = getWorld();
	if (points > 0)
		world.animateHeroDamage();
	if (world.isCombatTest())
	{
		world.recordTestDamage(points);
		points = std::min(points, getHp() - 1);
	}
	Actor::takeDamage(points);
}

std::wstring ActorPlayer::getHungryState() const
{
	if (foodLeft < 0)
		return L"Faint";	// 3
	else if (foodLeft < 150)
		return L"Weak";		// 2
	else if (foodLeft < 300)
		return L"Hungry";	// 1
	else
		return L"";			// 0
}

void ActorPlayer::eatFood()
{
	if (foodLeft < 0)
		foodLeft = 0;

	foodLeft += HungerTime - 200 + randomInt(400);

	if (foodLeft > StomachSize)
		foodLeft = StomachSize;

#ifdef _DEBUG
	std::cout << "Food Left: " << foodLeft << '\n';
#endif
}

void ActorPlayer::setRunning(bool flag)
{
	running = flag;
}

bool ActorPlayer::isRunning() const
{
	return running;
}

void ActorPlayer::run()
{
	if (!RunAction(lastDir).perform(*this))
	{
		running = false;
		return;
	}

	auto& world = getWorld();
	world.endPlayerTurn();
	world.getLevel().foreachActors([&](const Actor& actor)
	{
		if (running && actor.getType() == Actor::Enemy && !actor.isDead() && world.isVisible(actor))
			running = false;
	});
}

void ActorPlayer::revive()
{
	setDisguise(getChar());
	setColor(Color::White);

	stats.hp = stats.maxhp;
	foodLeft = HungerTime;

	// remove effects
	flags = 0;
	effects.clear();
}

void ActorPlayer::digest()
{
	/* daemons.c */
	// stomach: Digest the hero's food

	auto oldState = getHungryState();

	if (foodLeft <= 0)
	{
		if (foodLeft-- < -StarveTime)
		{
			message(L"you died by starvation.", Color::Blood);
			kill();
		}

		else if (!hasFlag(Actor::NoCommand) && randomInt(5) == 0)
		{
			addEffect(Actor::NoCommand, randomInt(8) + 4);

			message(chooseStr(L"the munchies overpower your motor capabilities.  You freak out.",
							  L"you feel too weak from lack of food.  You faint."), Color::White);
		}
	}

	else
	{
		int oldFood = foodLeft;

		if (getEquipment(Actor::LeftRing))
			foodLeft -= getEquipment(Actor::LeftRing)->ringEat();
		if (getEquipment(Actor::RightRing))
			foodLeft -= getEquipment(Actor::RightRing)->ringEat();
		
		foodLeft -= 1;
		foodLeft -= (amulet ? 1 : 0);

		if (foodLeft < MoreTime && oldFood >= MoreTime)
			message(chooseStr(L"the munchies are interfering with your motor capabilites.",
							  L"you are starting to feel weak."), Color::White);
		
		else if (foodLeft < MoreTime * 2 && oldFood >= MoreTime * 2)
			message(chooseStr(L"you are getting the munchies.",
							  L"you are starting to get hungry."), Color::White);
	}

	const auto newState = getHungryState();
	if (newState != oldState)
	{
		if (oldState.empty() && newState == L"Hungry")
			playSound(SoundID::Hunger);
		removeFlag(Actor::IsRunning);
		running = false;
	}
}

int ActorPlayer::naturalHealingTurn() const
{
	return stats.level < 8 ? 21 - 2 * stats.level : 3;
}

bool ActorPlayer::regenerationPending() const
{
	return stats.hp > 0 && stats.hp < stats.maxhp && quiet + 1 == naturalHealingTurn();
}

void ActorPlayer::recordLevel(int level)
{
	highestLevel = std::max(highestLevel, level);
}

int ActorPlayer::upgradePoints() const
{
	return highestLevel - 1 - upgradeRanks[0] - upgradeRanks[1] - upgradeRanks[2];
}

int ActorPlayer::upgradeRank(Upgrade upgrade) const
{
	return upgradeRanks[static_cast<std::size_t>(upgrade)];
}

int ActorPlayer::getArmor() const
{
	return Actor::getArmor() - upgradeRank(Upgrade::Defense);
}

bool ActorPlayer::buyUpgrade(Upgrade upgrade)
{
	auto& rank = upgradeRanks[static_cast<std::size_t>(upgrade)];
	if (upgradePoints() <= 0 || rank == 2 || (upgrade == Upgrade::Strength && stats.str >= 31))
		return false;

	switch (upgrade)
	{
	case Upgrade::Health:
	{
		const int bonus = rank == 0 ? 4 : 6;
		stats.maxhp += bonus;
		break;
	}
	case Upgrade::Strength:
		changeStr(1);
		break;
	case Upgrade::Defense:
		break;
	}
	++rank;
	return true;
}

void ActorPlayer::resetUpgrades()
{
	const int health = upgradeRank(Upgrade::Health);
	stats.maxhp = std::max(1, stats.maxhp - (health >= 1 ? 4 : 0) - (health >= 2 ? 6 : 0));
	stats.hp = std::min(stats.hp, stats.maxhp);
	const int strength = upgradeRank(Upgrade::Strength);
	stats.maxstr = std::max(3, stats.maxstr - strength);
	stats.str = std::clamp(stats.str - strength, 3, stats.maxstr);
	upgradeRanks.fill(0);
}

void ActorPlayer::rest()
{
	/* daemons.c */
	// doctor: A healing daemon that restore hit points after rest

	int level = stats.level;
	int oldHp = stats.hp;

	++quiet;

	if (quiet >= naturalHealingTurn())
		stats.hp += level < 8 ? 1 : randomInt(level - 7) + 1;

	const int naturalHp = std::min(stats.hp, stats.maxhp);
	if (isEquipment(Actor::LeftRing, Ring::Regenerate))
		++stats.hp;
	if (isEquipment(Actor::RightRing, Ring::Regenerate))
		++stats.hp;

	if (oldHp != stats.hp)
	{
		if (stats.hp > stats.maxhp)
			stats.hp = stats.maxhp;

		if (stats.hp > oldHp)
		{
			auto& status = getStatus();
			status.setHp(oldHp, stats.maxhp);
			if (naturalHp > oldHp)
				status.setHp(naturalHp, stats.maxhp, true);
			if (stats.hp > naturalHp)
				status.setHp(stats.hp, stats.maxhp);
		}
		quiet = 0;
	}

	// TODO: �÷��̾ ������ �ϰų�, ���ϴ� ��� quiet = 0
}

/* init.c */
// init_player: Roll her up
ActorPlayer::Ptr ActorPlayer::createActor()
{
	auto actor = std::make_unique<ActorPlayer>(L'@');
	
	actor->type = Actor::Hero;
	actor->setColor(Color::White);
	actor->addFlag(Actor::IsRunning); // REMOVE: Remove this, just added for test

	actor->stats = InitStats;
	actor->foodLeft = HungerTime;

	auto food = Item::createItem(ItemType::Food, 0);
	food->addFlag(Item::IsFound);
	actor->addPack(std::move(food));

	// +1 ring mail
	auto armor = Armor::createArmor(Armor::RingMail, 1);
	armor->addFlag(Item::IsKnow);
	armor->addFlag(Item::IsFound);
	actor->setEquipment(Actor::Armor, armor.get());
	actor->addPack(std::move(armor));

	// A +1,+1 mace
	auto weapon = Weapon::createWeapon(Weapon::Mace, 1, 1);
	weapon->addFlag(Item::IsKnow);
	weapon->addFlag(Item::IsFound);
	actor->setEquipment(Actor::Weapon, weapon.get());
	actor->addPack(std::move(weapon));

	auto smallBombs = Item::createItem(ItemType::SmallBomb, 0);
	smallBombs->setCount(5);
	smallBombs->addFlag(Item::IsFound);
	actor->addPack(std::move(smallBombs));

	auto bombs = Item::createItem(ItemType::Bomb, 0);
	bombs->setCount(2);
	bombs->addFlag(Item::IsFound);
	actor->addPack(std::move(bombs));

	return actor;
}
