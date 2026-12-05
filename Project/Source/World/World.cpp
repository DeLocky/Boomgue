#include "World.hpp"
#include "ActorPlayer.hpp"
#include "../Game/Console.hpp"
#include "../Game/Status.hpp"
#include "../Game/WorldSave.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../Graphics/Color.hpp"
#include "../Utility/Utility.hpp"
#include "../Utility/Language.hpp"
#include "../Action/WalkAction.hpp"
#include "../Action/MonsterAction.hpp"
#include "../Action/AttackAction.hpp"
#include "../States/Help.hpp"
#include "../States/Inventory.hpp"

#include "Items/Potion.hpp"
#include "Items/Scroll.hpp"
#include "Items/Weapon.hpp"
#include "Items/Armor.hpp"
#include "Items/Ring.hpp"
#include "Items/Stick.hpp"

#include <SFML/Window/Event.hpp>
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace
{
	const auto arrowStep = sf::milliseconds(50);
	const auto attackDuration = sf::milliseconds(130);
	const auto emuPeckDuration = sf::milliseconds(270);
	constexpr float emuWindup = 0.52f;
	const auto enemyAttackPause = sf::milliseconds(190);
	const auto damageShakeDuration = sf::milliseconds(170);
	const auto tileMotionDuration = sf::milliseconds(75);
	const auto betweenSteps = sf::milliseconds(45);
	const auto snakeSettleDuration = sf::milliseconds(120);
	const auto snakeRollDuration = sf::milliseconds(320);
	constexpr float snakeRollLanding = 0.72f;
	const auto snakeDashDuration = sf::milliseconds(90);
	const auto rattleDuration = sf::milliseconds(240);

	wchar_t chargeGlyph(sf::Vector2i direction)
	{
		if (direction.y < 0)
			return L'\uE002';
		if (direction.y > 0)
			return L'\uE003';
		return direction.x < 0 ? L'\uE001' : L'\uE000';
	}
}

struct World::CombatTest
{
	ScopedRandomState randomState;
	Rng rng{20261203};
	Level level{rng, 62, 17};
	MessageLog log;
	Status status;
	MessageLog& originalLog;
	Status& originalStatus;
	ActorPlayer* originalHero;
	float originalFov;
	int gripHits = Actor::getGripHits();
	int itemGroup = Item::Group;
	unsigned long long potionKnowledge = Potion::knowledge();
	unsigned long long scrollKnowledge = Scroll::knowledge();
	unsigned long long stickKnowledge = Stick::knowledge();
	unsigned long long ringKnowledge = Ring::knowledge();
	int pendingIdentification = -1;
	PlayerMovement originalMovement;
	bool hallucination = BloomEffect::hallucination;
	bool damageFreeHero = false;
	int damage = 0;
	int lastDamage = 0;
	int dealt = 0;
	int lastDealt = 0;
	int turns = 0;
	wchar_t damageSource = L'\0';

	CombatTest(MessageLog& log, Status& status, ActorPlayer* hero, float fov)
		: log(log), status(status), originalLog(log), originalStatus(status), originalHero(hero), originalFov(fov) {}
};

World::~World() = default;


const std::vector<World::TestItem> World::testItems = []
{
	std::vector<World::TestItem> catalog;
	const auto add = [&](ItemType type, int count)
	{
		for (int which = 0; which < count; ++which)
			catalog.push_back({type, which});
	};
	add(ItemType::Potion, Potion::MaxPotions);
	add(ItemType::Scroll, Scroll::MaxScrolls);
	add(ItemType::Food, 2);
	add(ItemType::Weapon, Weapon::MaxWeapons);
	add(ItemType::Armor, Armor::MaxArmors);
	add(ItemType::Ring, Ring::MaxRings);
	add(ItemType::Stick, Stick::MaxSticks);
	add(ItemType::Bomb, 1);
	add(ItemType::SmallBomb, 1);
	add(ItemType::Gold, 1);
	add(ItemType::Amulet, 1);
	return catalog;
}();

std::wstring World::TestItem::name() const
{
	switch (type)
	{
	case ItemType::Potion: return Potion::knownName(which);
	case ItemType::Scroll: return Scroll::knownName(which);
	case ItemType::Food: return which == 0 ? translate(L"Food ration", L"Порция еды") : translate(L"Slime mold", L"Слизевик");
	case ItemType::Weapon: return Weapon::knownName(which);
	case ItemType::Armor: return Armor::knownName(which);
	case ItemType::Ring: return Ring::knownName(which);
	case ItemType::Stick: return Stick::knownName(which);
	case ItemType::Bomb: return translate(L"Bomb", L"Бомба");
	case ItemType::SmallBomb: return translate(L"Small bomb", L"Малая бомба");
	case ItemType::Gold: return translate(L"Gold piece", L"Золотая монета");
	case ItemType::Amulet: return translate(L"Amulet of Yendor", L"Амулет Йендора");
	default: return {};
	}
}


std::wstring World::TestItem::stats() const
{
	switch (type)
	{
	case ItemType::Weapon:
	{
		const ScopedRandomState randomState;
		const int originalGroup = Item::Group;
		const auto item = Weapon::createWeapon(which);
		Item::Group = originalGroup;
		const auto formatDice = [](const std::string& damage)
		{
			std::wstring result(damage.begin(), damage.end());
			std::replace(result.begin(), result.end(), L'x', L'd');
			return result;
		};
		auto result = std::wstring(translate(L"Base damage: ", L"Базовый урон: ")) + formatDice(item->getDamage());
		if (item->getDamage() != item->getDamageThrown())
			result += translate(L"   Ranged: ", L"   На расстоянии: ") + formatDice(item->getDamageThrown());
		return result;
	}
	case ItemType::Armor:
		return translate(L"Protection: ", L"Защита: ") + std::to_wstring(10 - Armor::createArmor(which)->getArmor());
	case ItemType::Ring:
		switch (which)
		{
		case Ring::Protect: return translate(L"Protection +1", L"Защита +1");
		case Ring::AddHit: return translate(L"Accuracy +1", L"Точность +1");
		case Ring::AddDamage: return translate(L"Damage +1", L"Урон +1");
		case Ring::AddStrength: return translate(L"Strength +1", L"Сила +1");
		default: return {};
		}
	case ItemType::Stick: return translate(L"Charges: 5", L"Заряды: 5");
	case ItemType::Bomb: return translate(L"Damage: 3d4 at centre, 1d4 nearby", L"Урон: 3d4 в центре, 1d4 вокруг");
	case ItemType::SmallBomb: return translate(L"Damage: 2d4 at centre, 1 nearby", L"Урон: 2d4 в центре, 1 вокруг");
	default: return {};
	}
}

const std::array<Actor::Flags, 6> World::testEffectFlags{{
	Actor::IsHasted, Actor::IsSlowed, Actor::IsConfused, Actor::IsInvisible, Actor::IsCancelled, Actor::IsHeld
}};

void World::startCombatTest(const std::array<int, 26>& enemies, int heroLevel, int harmlessSnakes,
	const std::vector<int>& items, const TestEffectDurations& effects)
{
	stopCombatTest();
	GameObject::setWorld(*this);
	combatTest = std::make_unique<CombatTest>(getLog(), getStatus(), playerActor, fovRange);
	auto& test = *combatTest;
	std::swap(test.pendingIdentification, pendingIdentification);
	test.originalMovement = std::move(playerMovement);
	test.log.setPosition(test.originalLog.getPosition());
	test.status.setPosition(test.originalStatus.getPosition());
	GameObject::setLog(test.log);
	GameObject::setStatus(test.status);
	test.log.clear();
	test.status.clear();
	currentLevel = &test.level;
	BloomEffect::hallucination = false;
	Actor::setGripHits(0);
	clearTurnAnimations();

	const auto paint = [&](int x, int y, Tile::Type type)
	{
		auto& tile = currentLevel->at(x, y);
		tile.type = type;
		tile.color = type == Tile::Wall ? sf::Color(90, 100, 119) : sf::Color(163, 176, 174);
		tile.passable = type != Tile::Wall && type != Tile::Unused;
		tile.transparent = tile.passable && type != Tile::Door;
		tile.explored = true;
	};
	for (int x = 0; x < currentLevel->width; ++x)
		for (int y = 0; y < currentLevel->height; ++y)
			paint(x, y, Tile::Unused);
	std::vector<sf::Vector2i> positions;
	for (int left : {2, 24, 46})
	{
		currentLevel->rooms.emplace_back(left, 3, 12, 11);
		const auto first = positions.size();
		for (int y = 3; y < 14; ++y)
			for (int x = left; x < left + 12; ++x)
			{
				paint(x, y, Tile::Floor);
				if (x >= left + 3)
					positions.emplace_back(x, y);
			}
		std::vector<sf::Vector2i> roomPositions(positions.begin() + first, positions.end());
		test.rng.shuffle(roomPositions);
		std::copy(roomPositions.begin(), roomPositions.end(), positions.begin() + first);
	}
	for (int left : {14, 36})
		for (int x = left; x < left + 10; ++x)
			paint(x, 8, x == left || x == left + 9 ? Tile::Door : Tile::Corridor);

	for (int y = 1; y < currentLevel->height - 1; ++y)
		for (int x = 1; x < currentLevel->width - 1; ++x)
			if (currentLevel->at(x, y).type == Tile::Unused
				&& std::any_of(Direction::All.begin(), Direction::All.end(), [&](const auto& step)
					{ return currentLevel->at(sf::Vector2i(x, y) + step).passable; }))
				paint(x, y, Tile::Wall);

	auto hero = ActorPlayer::createActor();
	std::erase_if(hero->pack, [](const auto& item) { return item->isBomb(); });
	playerActor = hero.get();
	test.damageFreeHero = heroLevel == damageFreeHeroLevel;
	const int level = std::clamp(heroLevel, 1, maxCombatTestHeroLevel);
	if (level > 1)
		playerActor->gainExp(Actor::experienceTarget(level - 1));
	playerActor->setPosition({3, 8});
	currentLevel->attach(std::move(hero));
	std::size_t next = 0;
	const auto placeEnemies = [&](wchar_t glyph, int count, bool harmless)
	{
		for (int i = 0; i < count && next < positions.size(); ++i)
		{
			auto monster = Actor::createMonster(glyph, combatTestDepth);
			monster->setPosition(positions[next++]);
			if (harmless)
				monster->makeHarmlessSnake();
			const auto& durations = effects[harmless ? enemies.size() : glyph - L'A'];
			for (std::size_t effect = 0; effect < testEffectFlags.size(); ++effect)
				if (durations[effect] > 0 && !monster->hasFlag(testEffectFlags[effect]))
					monster->addEffect(testEffectFlags[effect], durations[effect] - 1);
			currentLevel->attach(std::move(monster));
		}
	};
	for (std::size_t type = 0; type < enemies.size(); ++type)
		placeEnemies(static_cast<wchar_t>(L'A' + type), enemies[type], false);
	placeEnemies(L'S', harmlessSnakes, true);

	for (std::size_t index = 0; index < std::min(testItems.size(), items.size()); ++index)
		for (int count = 0; count < items[index]; ++count)
		{
			const auto [type, which] = testItems[index];
			Item::Ptr item;
			switch (type)
			{
			case ItemType::Gold: item = Item::createGold(1); break;
			case ItemType::Amulet: item = std::make_unique<Item>(ItemType::Amulet); break;
			case ItemType::Stick: item = Stick::createStick(which, 5); break;
			case ItemType::Ring:
				item = Ring::createRing(which, which == Ring::Protect || which == Ring::AddHit
					|| which == Ring::AddDamage || which == Ring::AddStrength ? 1 : 0);
				break;
			default: item = Item::createItem(type, which); break;
			}
			item->setCount(1);
			item->identify();
			playerActor->addPack(std::move(item));
		}
	resetFovRange();
	reloadFov();
	computeFov();
	updateStatus();
}

void World::stopCombatTest()
{
	if (!combatTest)
		return;
	auto& test = *combatTest;
	currentLevel = levels.empty() ? nullptr : levels[currentDepth - 1].get();
	playerActor = test.originalHero;
	fovRange = test.originalFov;
	Actor::setGripHits(test.gripHits);
	Item::Group = test.itemGroup;
	Potion::restoreKnowledge(test.potionKnowledge);
	Scroll::restoreKnowledge(test.scrollKnowledge);
	Stick::restoreKnowledge(test.stickKnowledge);
	Ring::restoreKnowledge(test.ringKnowledge);
	pendingIdentification = test.pendingIdentification;
	BloomEffect::hallucination = test.hallucination;
	GameObject::setLog(test.originalLog);
	GameObject::setStatus(test.originalStatus);
	auto originalMovement = std::move(test.originalMovement);
	combatTest.reset();
	clearTurnAnimations();
	playerMovement = std::move(originalMovement);
	if (currentLevel)
	{
		reloadFov();
		computeFov();
	}
	else
		GameObject::clearWorld();
}

bool World::isDamageFreeTest() const { return combatTest && combatTest->damageFreeHero; }
int World::testDamage() const { return combatTest ? combatTest->damage : 0; }
int World::testLastDamage() const { return combatTest ? combatTest->lastDamage : 0; }
int World::testDamageDealt() const { return combatTest ? combatTest->dealt : 0; }
int World::testLastDamageDealt() const { return combatTest ? combatTest->lastDealt : 0; }
int World::testTurns() const { return combatTest ? combatTest->turns : 0; }
wchar_t World::testDamageSource() const { return combatTest ? combatTest->damageSource : L'\0'; }

void World::recordTestDamage(int points, bool dealt)
{
	if (!combatTest)
		return;
	if (dealt)
	{
		combatTest->lastDealt += points;
		combatTest->dealt += points;
	}
	else
	{
		combatTest->lastDamage += points;
		combatTest->damage += points;
	}
}

void World::noteHit(const Actor& attacker, const Actor& target)
{
	if (combatTest && target.getType() == Actor::Hero)
		combatTest->damageSource = attacker.getChar();
}

bool World::shouldDelayEnemyAttack(const Actor* attacker) const
{
	return enemyPhase && (!enemyAttackStarted || (attacker && std::any_of(motions.begin(), motions.end(),
		[&](const Motion& motion) { return motion.actor == attacker; })));
}

void World::delayEnemyAttack(std::function<void()> attack)
{
	if (!enemyPhase)
	{
		attack();
		return;
	}

	enemyAttackDelay = shouldDelayEnemyAttack() ? enemyAttackPause : sf::Time::Zero;
	enemyAttackStarted = true;
	delayedEnemyAttack = std::move(attack);
}

bool World::continueDelayedEnemyAttack(std::function<void()> continuation)
{
	if (!delayedEnemyAttack)
		return false;
	delayedEnemyAttack = [attack = std::move(delayedEnemyAttack), next = std::move(continuation)]()
	{
		attack();
		next();
	};
	return true;
}

void World::animateAttack(const Actor& attacker, sf::Vector2i target, sf::Time duration)
{
	if (!combatTest && !isVisible(attacker))
		return;
	const auto delta = sf::Vector2f(target - attacker.getPosition());
	const float length = std::hypot(delta.x, delta.y);
	if (length == 0.f)
		return;
	attackingActor = &attacker;
	attackDirection = delta / length;
	const auto defaultDuration = attacker.getChar() == L'E' ? emuPeckDuration : attackDuration;
	attackAnimationDuration = duration > sf::Time::Zero ? duration : defaultDuration;
	attackTime = attackAnimationDuration;
}

void World::animateEmuMiss(Actor& emu, sf::Vector2i destination, sf::Vector2i peckDirection)
{
	if (attackingActor == &emu)
	{
		attackingActor = nullptr;
		attackTime = sf::Time::Zero;
	}
	const auto from = emu.getPosition();
	emu.setPosition(destination);
	recordMotion(emu, from, {}, MotionStyle::EmuMiss, peckDirection);
}

void World::resolveEmuCollision(Actor& emu, sf::Vector2i landing, Actor* bystander)
{
	animateAttack(emu, landing);
	delayEnemyAttack([this, &emu, bystander]
	{
		if (bystander)
		{
			bystander->takeDamage(rollDice(1, 2));
			playSound(SoundID::MonsterHit);
			if (isVisible(*bystander) || isCombatTest())
				message(translate(L"The emu clips {0}.", L"Эму задевает {0}."), { *bystander });
			if (!bystander->isDead())
				bystander->startRun();
			return;
		}

		emu.addFlag(Actor::IsImmobilized);
		if (isVisible(emu) || isCombatTest())
			message(translate(L"The emu hits the wall and stops.", L"Эму ударяется о стену и замирает."));
	});
}

void World::recordMotion(Actor& actor, sf::Vector2i from, std::optional<sf::Vector2f> arcCenter,
	MotionStyle style, sf::Vector2i offsetDirection)
{
	const bool rolling = style == MotionStyle::Roll;
	const auto to = actor.getPosition();
	if ((!rolling && from == to) || std::any_of(motions.begin(), motions.end(),
		[&](const Motion& motion) { return motion.actor == &actor && motion.to == to; }))
		return;

	if (style == MotionStyle::Step && !arcCenter)
	{
		auto first = std::find_if(motions.begin(), motions.end(), [&](const Motion& motion)
		{
			return motion.actor == &actor && motion.to == from && !motion.via && !motion.arcCenter
				&& motion.remaining == motion.duration
				&& (motion.style == MotionStyle::Step || motion.style == MotionStyle::SnakeStep);
		});
		if (first != motions.end())
		{
			first->via = from;
			first->to = to;
			first->style = MotionStyle::Step;
			first->remaining = first->duration = tileMotionDuration + betweenSteps + tileMotionDuration;
			return;
		}
	}

	auto duration = tileMotionDuration;
	const auto glyph = actor.getChar();
	if (glyph == L'R' || glyph == L'S')
	{
		const auto step = to - from;
		const Direction heading(sign(step.x), sign(step.y));
		if (style == MotionStyle::Step)
		{
			style = MotionStyle::SnakeStep;
			duration += snakeSettleDuration;
			offsetDirection = heading;
			if (heading.x != 0 && heading.y != 0)
			{
				if (heading.x == actor.lastDir.x && heading.y != actor.lastDir.y)
					offsetDirection.x = 0;
				else if (heading.y == actor.lastDir.y && heading.x != actor.lastDir.x)
					offsetDirection.y = 0;
			}
		}
		if (step != sf::Vector2i{})
			actor.lastDir = heading;
	}
	if (rolling)
		duration = snakeRollDuration;
	else if (style == MotionStyle::EscapeDash)
		duration = snakeDashDuration;
	else if (style == MotionStyle::EmuMiss)
		duration = emuPeckDuration;

	if (rolling || combatTest || isVisible(actor))
		motions.push_back({&actor, from, to, duration, duration, arcCenter, style, offsetDirection, {}});
}

void World::movePlayerStep(sf::Vector2i destination)
{
	moveAnimated(*playerActor, destination);
	playerMovement.moved = true;
	const int radius = playerActor->getNoise();
	if (radius == 0)
		return;

	std::vector<sf::Vector2i> heard{destination};
	std::size_t next = 0;
	for (int distance = 0; distance < radius && next < heard.size(); ++distance)
	{
		const auto end = heard.size();
		for (; next < end; ++next)
		{
			const auto from = heard[next];
			for (const auto& direction : Direction::Cardinal)
			{
				const auto cell = from + direction;
				if (currentLevel->isInBounds(cell) && currentLevel->at(cell).passable
					&& std::find(heard.begin(), heard.end(), cell) == heard.end())
					heard.push_back(cell);
			}
		}
	}

	for (const auto& cell : heard)
		if (!hearsPlayerStep(cell))
			playerMovement.audibleCells.push_back(cell);
}

bool World::hearsPlayerStep(sf::Vector2i position) const
{
	const auto& heard = playerMovement.audibleCells;
	return std::find(heard.begin(), heard.end(), position) != heard.end();
}

void World::moveAnimated(Actor& actor, sf::Vector2i destination, std::optional<sf::Vector2f> arcCenter)
{
	const auto from = actor.getPosition();
	actor.setPosition(destination);
	recordMotion(actor, from, arcCenter);
}

sf::Vector2f World::visualPosition(const Actor& actor) const
{
	const auto position = actor.getPosition();
	auto motion = std::find_if(motions.begin(), motions.end(), [&](const Motion& step)
	{
		return step.actor == &actor && step.to == position;
	});
	if (motion == motions.end())
		return sf::Vector2f(position);
	if (motion->via)
	{
		const auto elapsed = motion->duration - motion->remaining;
		const sf::Vector2f middle(*motion->via);
		if (elapsed < tileMotionDuration)
			return sf::Vector2f(motion->from) + (middle - sf::Vector2f(motion->from))
				* (elapsed.asSeconds() / tileMotionDuration.asSeconds());
		const auto second = std::max(sf::Time::Zero, elapsed - tileMotionDuration - betweenSteps);
		return middle + (sf::Vector2f(position) - middle) * (second.asSeconds() / tileMotionDuration.asSeconds());
	}
	const auto travelDuration = motion->style == MotionStyle::SnakeStep ? tileMotionDuration : motion->duration;
	const float progress = std::min((motion->duration - motion->remaining).asSeconds() / travelDuration.asSeconds(), 1.f);
	if (motion->style == MotionStyle::EmuMiss)
	{
		const auto start = sf::Vector2f(motion->from);
		const auto heading = sf::Vector2f(motion->offsetDirection);
		if (progress < emuWindup)
			return start - heading * (0.16f * std::sin(3.14159265f * progress / emuWindup));

		const float stride = (progress - emuWindup) / (1.f - emuWindup);
		const auto step = sf::Vector2f(position - motion->from);
		const float peck = 0.22f * std::sin(3.14159265f * stride);
		return start + step * stride + (heading - step) * peck;
	}
	if (motion->style == MotionStyle::Roll)
	{
		const float travel = std::clamp((progress - 0.1f) / (snakeRollLanding - 0.1f), 0.f, 1.f);
		const float eased = travel * travel * (3.f - 2.f * travel);
		return sf::Vector2f(motion->from) + sf::Vector2f(motion->to - motion->from) * eased;
	}
	if (motion->style == MotionStyle::SnakeStep && motion->remaining < snakeSettleDuration)
	{
		const float phase = 1.f - motion->remaining.asSeconds() / snakeSettleDuration.asSeconds();
		const auto direction = sf::Vector2f(motion->offsetDirection);
		const float distance = 0.14f * std::sin(3.14159265f * phase);
		return sf::Vector2f(motion->to) + direction * (distance / std::hypot(direction.x, direction.y));
	}
	if (motion->arcCenter)
	{
		const auto center = *motion->arcCenter;
		const auto start = sf::Vector2f(motion->from) - center;
		const auto end = sf::Vector2f(motion->to) - center;
		const float angle = std::atan2(start.x * end.y - start.y * end.x, start.x * end.x + start.y * end.y) * progress;
		const float cosine = std::cos(angle), sine = std::sin(angle);
		const float startRadius = std::hypot(start.x, start.y);
		const float endRadius = std::hypot(end.x, end.y);
		if (startRadius > 0.f)
		{
			const float scale = 1.f + (endRadius / startRadius - 1.f) * progress;
			return center + sf::Vector2f(start.x * cosine - start.y * sine, start.x * sine + start.y * cosine) * scale;
		}
	}
	return sf::Vector2f(motion->from) + sf::Vector2f(motion->to - motion->from) * progress;
}

void World::beginCharge(Actor& actor, Direction direction, int steps, sf::Vector2i aim, ChargeKind kind)
{
	if (kind == ChargeKind::Centaur && ((direction.x == 0) == (direction.y == 0)))
		return;
	if (kind != ChargeKind::SnakeEscape && shouldDelayEnemyAttack())
	{
		delayEnemyAttack([this, &actor, direction, steps, aim, kind]
		{
			beginCharge(actor, direction, steps, aim, kind);
		});
		return;
	}
	charge.emplace(Charge{&actor, direction, steps, aim, kind});
}

void World::beginSnakeEscape(Actor& actor, Direction roll, Direction jump, int jumpSteps)
{
	const auto from = actor.getPosition();
	actor.setPosition(from + roll);
	recordMotion(actor, from, {}, MotionStyle::Roll, jumpSteps > 0 ? jump : roll);
	if (jumpSteps > 0)
		beginCharge(actor, jump, jumpSteps, {}, ChargeKind::SnakeEscape);
}

void World::advanceCharge()
{
	if (!charge || !motions.empty())
		return;
	auto& attacker = *charge->attacker;
	const auto direction = charge->direction;
	const auto from = attacker.getPosition();
	const auto next = from + direction;
	const auto open = [&](sf::Vector2i pos)
	{
		return currentLevel->isInBounds(pos) && currentLevel->at(pos).passable;
	};
	const auto canStep = [&](sf::Vector2i first, sf::Vector2i second)
	{
		return open(second) && (first.x == second.x || first.y == second.y
			|| open({first.x, second.y}) || open({second.x, first.y}));
	};
	if (attacker.isDead() || playerActor->isDead() || charge->steps <= 0 || !canStep(from, next))
	{
		charge.reset();
		return;
	}

	const auto occupant = currentLevel->actorAt(next);
	if (charge->kind == ChargeKind::SnakeEscape)
	{
		const auto hero = playerActor->getPosition();
		const auto before = from - hero, after = next - hero;
		const bool closesDistance = std::max(std::abs(after.x), std::abs(after.y)) < std::max(std::abs(before.x), std::abs(before.y))
			|| lengthSquared(after) < lengthSquared(before);
		if (occupant || closesDistance || !currentLevel->roomAt(from).contains(next))
		{
			charge.reset();
			return;
		}
	}
	if (!occupant)
	{
		--charge->steps;
		if (charge->kind == ChargeKind::SnakeEscape)
		{
			attacker.setPosition(next);
			recordMotion(attacker, from, {}, MotionStyle::EscapeDash);
		}
		else
			moveAnimated(attacker, next);
		return;
	}
	const bool unicorn = charge->kind == ChargeKind::Unicorn;
	const bool push = unicorn || next != charge->aim;
	charge.reset();
	if (occupant != playerActor)
		return;

	animateAttack(attacker, next);
	noteHit(attacker, *playerActor);
	playSound(SoundID::MonsterHit);
	if (unicorn)
		playerActor->takeDamage(Actor::unicornCharge.roll());
	if (playerActor->isDead())
	{
		playerActor->death(attacker.getAName());
		updateStatus();
		return;
	}

	const auto pushed = next + direction;
	const bool moved = push && canStep(next, pushed) && !currentLevel->actorAt(pushed);
	if (moved)
	{
		moveAnimated(*playerActor, pushed);
		moveAnimated(attacker, next);
		computeFov();
	}
	if (!playerActor->hasFlag(Actor::IsImmobilized))
		playerActor->addEffect(Actor::IsImmobilized, 0);
	if (unicorn)
		message(translate(L"The unicorn knocks you off balance!", L"Единорог сбивает тебя с ног!"));
	else if (moved)
		message(translate(L"The centaur shoves you back!", L"Кентавр отталкивает тебя назад!"));
	else
		message(translate(L"The centaur's dash pins you!", L"Рывок кентавра обездвиживает тебя!"));
	updateStatus();
}

void World::animateRattle()
{
	rattleDelay = rattleDuration;
	rattlePhase = 0.f;
}

void World::animateHeroDamage()
{
	damageShakeTime = damageShakeDuration;
}

sf::Vector2f World::damageShakeOffset() const
{
	const float remaining = damageShakeTime.asSeconds() / damageShakeDuration.asSeconds();
	const float wave = (1.f - remaining) * 19.f;
	return {2.3f * remaining * std::sin(wave), 1.2f * remaining * std::sin(wave * 1.34f)};
}

void World::clearTurnAnimations()
{
	arrows.clear();
	enemyOrder.clear();
	playerMovement = {};
	enemyPhase = false;
	enemyAttackStarted = false;
	enemyAttackDelay = sf::Time::Zero;
	delayedEnemyAttack = {};
	attackingActor = nullptr;
	centaurCombo.reset();
	attackTime = damageShakeTime = rattleDelay = sf::Time::Zero;
	rattlePhase = 0.f;
	motions.clear();
	charge.reset();
}

wchar_t World::arrowGlyph(sf::Vector2i direction)
{
	if (direction.y < 0)
		return direction.x < 0 ? L'\u2196' : direction.x > 0 ? L'\u2197' : L'\u2191';
	if (direction.y > 0)
		return direction.x < 0 ? L'\u2199' : direction.x > 0 ? L'\u2198' : L'\u2193';
	return direction.x < 0 ? L'\u2190' : L'\u2192';
}

void World::fireArrow(std::vector<sf::Vector2i> path, const Actor& shooter, sf::Vector2i direction, int damage)
{
	if (!path.empty() && shooter.getType() == Actor::Enemy && shouldDelayEnemyAttack())
	{
		delayEnemyAttack([this, path = std::move(path), &shooter, direction, damage]() mutable
		{
			fireArrow(std::move(path), shooter, direction, damage);
		});
		return;
	}
	if (!path.empty())
	{
		animateAttack(shooter, path.front());
		arrows.push_back({std::move(path), arrowGlyph(direction), sf::Time::Zero, shooter.getPosition(), damage, shooter.getLevel()});
	}
}

bool World::isWaitOrMove(sf::Keyboard::Key key)
{
	using K = sf::Keyboard;
	switch (key)
	{
	case K::Space: case K::Enter: case K::Z: case K::Period: case K::Numpad5: case K::Delete:
	case K::Up: case K::Down: case K::Left: case K::Right:
	case K::Home: case K::End: case K::PageUp: case K::PageDown:
	case K::Numpad1: case K::Numpad2: case K::Numpad3: case K::Numpad4:
	case K::Numpad6: case K::Numpad7: case K::Numpad8: case K::Numpad9:
	case K::H: case K::J: case K::K: case K::L: case K::Y: case K::U: case K::N:
		return true;
	default:
		return false;
	}
}

World::World(int loadSlot, bool testOnly)
	: console(232, 84, getUiFont(), 20)
	, fov(console)
{
	if (testOnly)
	{
		Item::initItems(rng);
		return;
	}
	getStatus().clear();
	wanderTime = spread(70);
	if (loadSlot > 0)
	{
		WorldSave::load(loadSlot, *this);
		GameObject::setWorld(*this);
		BloomEffect::hallucination = playerActor->hasFlag(Actor::IsHallucinating);
		reloadFov();
		computeFov();
		updateStatus();
		return;
	}

	GameObject::setWorld(*this);
	Actor::setGripHits(0);
	sf::Vector2i mapSize = console.getSize();

	auto level = std::make_unique<Level>(rng, mapSize.x, mapSize.y);
	currentLevel = level.get();
	levels.emplace_back(std::move(level));

	Item::initItems(rng);

	auto actor = ActorPlayer::createActor();
	playerActor = actor.get();
	currentLevel->attach(std::move(actor));

	dungeonGenerator.generate(*currentLevel, rng, currentDepth);
	playerActor->setPosition(currentLevel->upStairs);

	resetFovRange();
	fov.load(*currentLevel);
	computeFov();

	updateStatus();


}

#include "../Action/ItemAction.hpp"

void World::handleKeyboard(sf::Keyboard::Key key)
{
	if (isTurnAnimating())
		return;
	if (playerActor->hasFlag(Actor::NoCommand) || playerActor->hasFlag(Actor::IsImmobilized))
	{
		if (isWaitOrMove(key))
		{
			playSound(SoundID::Tick);
			if (playerActor->hasFlag(Actor::IsImmobilized))
				playerActor->ntimes = 1;
			endPlayerTurn();
		}
		return;
	}
	if (combatTest)
	{
		if (!isWaitOrMove(key) && key != sf::Keyboard::G)
			return;
		combatTest->lastDealt = 0;
		if (key == sf::Keyboard::Space || key == sf::Keyboard::Enter)
		{
			if (key == sf::Keyboard::Space)
				if (auto* item = currentLevel->itemAt(playerActor->getPosition()))
					PickUpAction(*item).perform(*playerActor);
			endPlayerTurn();
			return;
		}
	}

	switch (key)
	{
#ifdef _DEBUG
	case sf::Keyboard::LBracket:
		if (!playerActor->isDead() && currentDepth > 1)
		{
			ascend();
			computeFov();
			updateStatus();
		}
		break;

	case sf::Keyboard::RBracket:
		if (!playerActor->isDead())
		{
			descend();
			computeFov();
			updateStatus();
		}
		break;

	case sf::Keyboard::F2:
		debugDraw = !debugDraw;
		break;

	case sf::Keyboard::F3:
		for (auto& item : playerActor->pack)
			item->identify();
		break;

	case sf::Keyboard::F4:
		if (playerActor->isDead())
		{
			playerActor->revive();
			updateStatus();
			message(L"you revived.", Color::Blue);
		}
		break;

	case sf::Keyboard::Num1:
		for (int i = 0; i < Potion::MaxPotions; ++i)
		{
			auto item = Item::createItem(ItemType::Potion, i);
			item->identify();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;

	case sf::Keyboard::Num2:
		for (int i = 0; i < Scroll::MaxScrolls; ++i)
		{
			auto item = Item::createItem(ItemType::Scroll, i);
			item->identify();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;

	case sf::Keyboard::Num3:
		for (int i = 0; i < Weapon::MaxWeapons; ++i)
		{
			if (!Weapon::isAvailable(i))
				continue;

			auto item = Item::createItem(ItemType::Weapon, i);
			item->identify();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;

	case sf::Keyboard::Num4:
		for (int i = 0; i < Armor::MaxArmors; ++i)
		{
			auto item = Item::createItem(ItemType::Armor, i);
			item->identify();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;

	case sf::Keyboard::Num5:
		for (int i = 0; i < Ring::MaxRings; ++i)
		{
			auto item = Item::createItem(ItemType::Ring, i);
			item->identify();
			item->enchant();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;

	case sf::Keyboard::Num6:
		for (int i = 0; i < Stick::MaxSticks; ++i)
		{
			auto item = Item::createItem(ItemType::Stick, i);
			item->identify();
			item->addFlag(Item::IsFound);
			playerActor->addPack(std::move(item));
		}
		break;
#endif

	default:
		if (!playerActor->isDead())
		{
			auto action = player.getAction(key);

			if (action)
			{
				// NOTE: typeid, typeid().name, dynamic_cast() != nullptr
				if (typeid(*action) == typeid(RunAction))
				{
					playerActor->setRunning(true);
					playerActor->lastDir = dynamic_cast<RunAction*>(action.get())->dir;
				}

				else
				{
					if (action->perform(*playerActor))
						endPlayerTurn();
				}
			}
		}
		break;
	}
}

void World::update(sf::Time dt)
{
	// TODO: �׾����� �����̻� ����

	attackTime = std::max(sf::Time::Zero, attackTime - dt);
	enemyAttackDelay = std::max(sf::Time::Zero, enemyAttackDelay - dt);
	damageShakeTime = std::max(sf::Time::Zero, damageShakeTime - dt);
	rattleDelay = std::max(sf::Time::Zero, rattleDelay - dt);
	rattlePhase = std::fmod(rattlePhase + dt.asSeconds() / 0.42f, 1.f);
	sleepPhase = std::fmod(sleepPhase + dt.asSeconds() / 2.8f, 1.f);
	flightPhase = std::fmod(flightPhase + dt.asSeconds() / 0.85f, 1.f);
	for (auto& motion : motions)
		motion.remaining -= dt;
	motions.erase(std::remove_if(motions.begin(), motions.end(), [](const Motion& motion)
	{
		return motion.remaining <= sf::Time::Zero;
	}), motions.end());
	if (attackTime == sf::Time::Zero)
		attackingActor = nullptr;

	if (!playerActor->isDead())
	{
		if (!isTurnAnimating() && !playerActor->hasFlag(Actor::IsImmobilized)
			&& !playerActor->hasFlag(Actor::NoCommand) && playerActor->isRunning())
			playerActor->run();
	}

	currentLevel->update(dt);
	if (combatTest)
		combatTest->status.update(dt);
	arrows.erase(std::remove_if(arrows.begin(), arrows.end(), [&](Arrow& arrow)
	{
		arrow.elapsed += dt;
		while (arrow.elapsed >= arrowStep && arrow.nextCell < arrow.path.size())
		{
			arrow.elapsed -= arrowStep;
			auto* target = currentLevel->actorAt(arrow.path[arrow.nextCell++]);
			if (!target || target->isDead())
				continue;
			const bool hero = target == playerActor;
			if (!AttackAction::swing(arrow.level, target->getArmor(), 0))
			{
				if (hero)
				{
					playSound(SoundID::MonsterMiss);
					message(translate(L"The centaur's arrow misses you.", L"Стрела кентавра пролетает мимо."));
				}
				continue;
			}

			target->takeDamage(arrow.damage);
			playSound(SoundID::MonsterHit);
			if (hero)
			{
				if (auto* shooter = currentLevel->actorAt(arrow.source); shooter && shooter->getChar() == L'C')
					shooter->addFlag(Actor::CentaurMelee);
				if (combatTest)
					combatTest->damageSource = L'C';
				message(translate(L"The centaur's arrow hits you.", L"Стрела кентавра попадает в тебя."));
				if (playerActor->isDead())
				{
					playerActor->death(Actor::getMonsterName(L'C'));
					playerActor->setDisguise(L'%');
					playerActor->setColor(Color::Blood);
				}
				updateStatus();
			}
			else
			{
				target->startRun();
				if (isVisible(*target) || combatTest)
					message(translate(L"The centaur's arrow hits {0}.", L"Стрела кентавра попадает в {0}."), { *target });
			}
			return true;
		}
		return arrow.nextCell == arrow.path.size();
	}), arrows.end());

	advanceCentaurCombo(dt);
	advanceCharge();
	advanceEnemyPhase();
	removeStoppedSounds();
}

void World::draw(Console& interface)
{
	console.clear();

	if (debugDraw || combatTest)
		currentLevel->debugDraw(console);

	else
	{
		currentLevel->draw(console);
		fov.draw();
		currentLevel->postProcess(console);
	}

	for (const auto& actor : currentLevel->actors)
	{
		const auto pos = actor->getPosition();
		if (actor->isDead() || (!combatTest && !isVisible(*actor)))
			continue;
		if (actor->getChar() == L'K' && (actor->aiDelay > 0 || actor->aiPhase == 4) && pos == actor->aiHome)
		{
			console.scaleCharHeight(pos, 0.78f);
			continue;
		}
		if (actor->getDisguise() == actor->getChar() && actor->isAsleep())
		{
			const float phase = sleepPhase * 6.2831853f + 0.37f * pos.x + 0.23f * pos.y;
			console.scaleCharHeight(pos, 0.9f + 0.1f * std::cos(phase));
			continue;
		}

		if (actor->hasFlag(Actor::IsHarmlessSnake))
		{
			if (actor->aiPhase == 2)
				console.scaleCharHeight(pos, 0.78f);
			else if (actor->aiPhase == 1)
			{
				const float sway = std::sin(rattlePhase * 6.2831853f);
				console.rotateChar(pos, 0.17f * sway);
				console.offsetChar(pos, {0.35f * sway, 0.f});
			}
			continue;
		}

		const auto symbol = actor->getChar();
		const bool snake = symbol == L'R' || symbol == L'S';
		if (actor->aiPhase != 1 && !(actor->aiPhase == 2 && (symbol == L'C' || snake)))
			continue;
		if (snake && actor->getDisguise() == symbol)
		{
			if (rattlePhase >= 0.36f && rattlePhase < 0.76f)
				console.mirrorChar(pos);
			console.offsetChar(pos, {0.35f * std::sin(rattlePhase * 6.2831853f), 0.f});
		}
		else if ((symbol == L'U' && actor->aiPhase == 1) || (symbol == L'C' && actor->aiPhase == 2))
		{
			const auto delta = actor->aiTarget - pos;
			const sf::Vector2i direction(sign(delta.x), sign(delta.y));
			if (direction.x != 0 && direction.y != 0)
				continue;
			const auto mark = pos + direction;
			const wchar_t glyph = chargeGlyph(direction);
			if (delta != sf::Vector2i{} && currentLevel->isInBounds(mark) && !currentLevel->actorAt(mark))
				console.setChar(mark.x, mark.y, glyph, sf::Color(247, 201, 100));
			else
				console.setChar(pos.x, pos.y, glyph, sf::Color(247, 201, 100));
		}
	}
	for (const auto& motion : motions)
	{
		const auto& actor = *motion.actor;
		if (actor.isDead() || actor.getPosition() != motion.to || (!combatTest && !isVisible(actor)))
			continue;
		const auto offset = visualPosition(actor) - sf::Vector2f(motion.to);
		const auto tile = console.getTileSize();
		sf::Vector2f pixelOffset{offset.x * tile.x, offset.y * tile.y};
		if (motion.style == MotionStyle::Roll)
		{
			constexpr float pi = 3.14159265f;
			const float phase = 1.f - motion.remaining.asSeconds() / motion.duration.asSeconds();
			const float hop = std::clamp(phase / snakeRollLanding, 0.f, 1.f);
			const float landing = std::clamp((phase - snakeRollLanding) / (1.f - snakeRollLanding), 0.f, 1.f);
			const float recoil = std::sin(pi * landing);
			const float turn = std::clamp((phase - 0.12f) / (snakeRollLanding - 0.12f), 0.f, 1.f);
			if (turn > 0.12f && turn < 0.88f && actor.getDisguise() == actor.getChar()
				&& !playerActor->hasFlag(Actor::IsHallucinating))
				console.setChar(motion.to.x, motion.to.y, L'o', actor.getColor());
			console.scaleCharHeight(motion.to, 1.f - 0.2f * recoil);
			console.rotateChar(motion.to, (motion.to.x < motion.from.x ? -1.f : 1.f) * turn * 2.f * pi);
			pixelOffset.y -= 2.5f * std::sin(pi * hop);
			const auto direction = sf::Vector2f(motion.offsetDirection);
			if (direction != sf::Vector2f{})
				pixelOffset -= direction * (3.2f * recoil / std::hypot(direction.x, direction.y));
		}
		console.offsetChar(motion.to, pixelOffset);
	}
	for (const auto& actor : currentLevel->actors)
	{
		const auto glyph = actor->getChar();
		const bool flyingMonster = actor->getType() == Actor::Enemy && (glyph == L'B' || glyph == L'K');
		const bool perched = glyph == L'K' && (!currentLevel->isInBounds(actor->aiHome) || actor->getPosition() == actor->aiHome);
		const bool hovering = flyingMonster ? !actor->isAsleep() && !perched : actor->hasFlag(Actor::IsLevitating);
		if (!hovering || actor->isDead() || (actor.get() != playerActor && !combatTest && !isVisible(*actor)))
			continue;
		const auto visual = visualPosition(*actor);
		const auto pos = actor->getPosition();
		const auto tile = console.getTileSize();
		const bool hero = actor.get() == playerActor;
		const float angle = 6.2831853f * flightPhase + (hero ? 0.f : 0.31f * visual.x + 0.17f * visual.y);
		const float height = 0.24f + (hero ? 0.05f : 0.07f) * std::cos(angle);
		console.addFloorShadow(visual);
		console.offsetChar(pos, {0.f, -tile.y * height});
	}
	constexpr float centaurWindupReach = 2.f;
	const auto centaurWindupDuration = sf::milliseconds(90);
	if (centaurCombo && centaurCombo->nextStrike == 2 && centaurCombo->untilNext < centaurWindupDuration)
	{
		const auto& attacker = *centaurCombo->attacker;
		if (!attacker.isDead() && (combatTest || isVisible(attacker)))
		{
			const auto delta = sf::Vector2f(playerActor->getPosition() - attacker.getPosition());
			const float distance = std::hypot(delta.x, delta.y);
			const float phase = 1.f - centaurCombo->untilNext.asSeconds() / centaurWindupDuration.asSeconds();
			if (distance > 0.f)
				console.offsetChar(attacker.getPosition(), delta / distance * (-centaurWindupReach * phase));
		}
	}
	if (attackingActor && attackTime > sf::Time::Zero)
	{
		const auto found = std::find_if(currentLevel->actors.begin(), currentLevel->actors.end(),
			[&](const auto& actor) { return actor.get() == attackingActor; });
		if (found != currentLevel->actors.end() && !(*found)->isDead() && (combatTest || isVisible(**found)))
		{
			const float phase = 1.f - attackTime.asSeconds() / attackAnimationDuration.asSeconds();
			float reach = 3.f * std::sin(3.14159265f * phase);
			if (attackingActor->getChar() == L'E')
			{
				reach = phase < emuWindup ? -2.f * std::sin(3.14159265f * phase / emuWindup)
					: 3.f * std::sin(3.14159265f * (phase - emuWindup) / (1.f - emuWindup));
			}
			if (centaurCombo && centaurCombo->attacker == attackingActor && centaurCombo->nextStrike == 3)
				reach -= centaurWindupReach * std::max(0.f, 1.f - 4.f * phase);
			console.offsetChar((*found)->getPosition(), attackDirection * reach);
		}
	}
	for (const auto& arrow : arrows)
	{
		const auto pos = arrow.path[arrow.nextCell];
		if (combatTest || currentLevel->at(pos).visible)
			console.setChar(pos.x, pos.y, arrow.glyph, sf::Color(241, 213, 155));
	}

	if (playerActor->hasFlag(Actor::NoCommand))
	{
		int size = 3 - playerActor->getEffectDuration(Actor::NoCommand) % 4;

		// StatusWidth 20
		for (int i = 0; i < size; ++i)
			interface.setChar(21 + i, interface.getSize().y - 1, 0x00b7, sf::Color::White);
	}
}

World::FloorPreviewLoader::FloorPreviewLoader(const World& world)
	: world(world), rng(world.rng), generator(world.dungeonGenerator)
	, randomStream(ScopedRandomState::snapshot()), itemGroup(Item::Group), nextDepth(world.getDepth())
{
}

std::optional<World::FloorPreview> World::FloorPreviewLoader::next()
{
	const int depth = nextDepth++;
	const bool generated = static_cast<std::size_t>(depth) <= world.levels.size();
	const Level* level;
	std::unique_ptr<Level> future;
	if (generated)
		level = world.levels[depth - 1].get();
	else
	{
		const ScopedRandomState randomState(randomStream);
		struct PreviewItemGroup
		{
			int& preview;
			int original;
			~PreviewItemGroup() { preview = Item::Group; Item::Group = original; }
		} group{itemGroup, Item::Group};
		Item::Group = itemGroup;

		const auto size = world.console.getSize();
		future = std::make_unique<Level>(rng, size.x, size.y);
		try
		{
			generator.generate(*future, rng, depth);
		}
		catch (const std::runtime_error&)
		{
			return std::nullopt;
		}
		level = future.get();
	}

	FloorPreview floor{depth, {level->width, level->height}, {}, generated, level->generationGuide,
		level->secondaryGuide, level->generationBands, level->generationFrames, level->guideStyle, level->turnedGuide};
	floor.cells.reserve(level->width * level->height);
	for (int y = 0; y < level->height; ++y)
		for (int x = 0; x < level->width; ++x)
			floor.cells.push_back(level->at(x, y).type);
	floor.cells[level->upStairs.x + level->upStairs.y * level->width] = Tile::UpStairs;
	for (const auto& secret : level->secretRooms)
		floor.cells[secret.entrance.x + secret.entrance.y * level->width] = L'?';
	return floor;
}

int World::getDepth() const
{
	return currentDepth;
}

Level& World::getLevel() const
{
	return *currentLevel;
}

ActorPlayer& World::getPlayerActor() const
{
	return *playerActor;
}

bool World::isVisible(const Actor& actor) const
{
	if (&actor == playerActor)
		return true;

	if (playerActor->hasFlag(Actor::IsBlind))
		return false;

	if (!currentLevel->at(actor.getPosition()).visible)
		return false;

	if (!actor.hasFlag(Actor::IsInvisible))
		return true;

	return playerActor->hasFlag(Actor::CanSee)
		|| playerActor->hasRing(Ring::SeeInvisible);
}

bool World::isVisible(const Item& item) const
{
	if (playerActor->hasFlag(Actor::IsBlind))
		return false;

	return currentLevel->at(item.getPosition()).visible;
}

void World::ascend()
{
	if (combatTest)
		return;
	// TODO: Create the exit if you're at the first level and have the amulet

	if (playerActor->hasFlag(Actor::IsHallucinating))
		currentLevel->repaint();

	auto actor = currentLevel->detach(*playerActor);
	currentLevel = levels[--currentDepth - 1].get();
	currentLevel->attach(std::move(actor));

	playerActor->setPosition(currentLevel->downStairs);

	fov.load(*currentLevel);

	if (playerActor->hasFlag(Actor::IsHallucinating))
		currentLevel->colorize();

	playSound(SoundID::Stairs);
}

bool World::descend()
{
	if (combatTest)
		return false;
	const auto nextDepth = currentDepth + 1;
	const bool firstVisit = nextDepth > levels.size();
	if (firstVisit)
	{
		const auto mapSize = console.getSize();
		auto newLevel = std::make_unique<Level>(rng, mapSize.x, mapSize.y);
		try
		{
			dungeonGenerator.generate(*newLevel, rng, static_cast<int>(nextDepth));
		}
		catch (const std::runtime_error&)
		{
			message(translate(L"Could not generate a valid floor. Try descending again.",
				L"Не удалось построить этаж по правилам. Попробуй спуститься снова."), sf::Color::White);
			return false;
		}
		levels.emplace_back(std::move(newLevel));
	}

	if (playerActor->hasFlag(Actor::IsHallucinating))
		currentLevel->repaint();

	auto actor = currentLevel->detach(*playerActor);
	currentDepth = nextDepth;
	currentLevel = levels[currentDepth - 1].get();
	currentLevel->attach(std::move(actor));
	playerActor->setPosition(currentLevel->upStairs);

	fov.load(*currentLevel);
	if (playerActor->hasFlag(Actor::IsHallucinating))
		currentLevel->colorize();

	playSound(firstVisit ? SoundID::NewDepth : SoundID::Stairs);
	return true;
}

void World::aggravate()
{
	/* misc.c */
	// aggravate: Aggravate all the monsters on this level

	currentLevel->foreachActors([] (Actor& monster)
	{
		if (monster.getType() == Actor::Enemy)
			monster.wakeFromNoise();
	});
}

void World::endPlayerTurn()
{
	if (enemyPhase)
		return;
	computeFov();
	if (playerMovement.moved)
	{
		playerMovement.moved = false;
		if (++playerMovement.movesUsed < playerActor->getSpeed() && !playerActor->isDead())
		{
			updateStatus();
			return;
		}
	}
	if (combatTest)
	{
		++combatTest->turns;
		combatTest->lastDamage = 0;
	}

	if (!playerActor->isDead() && --playerActor->ntimes <= 0)
	{
		playerActor->ntimes = 1;
		playerActor->updateEffects();
		if (!combatTest)
		{
			playerActor->digest();
			playerActor->rest();
		}

		for (const auto& monster : currentLevel->actors)
			if (monster.get() != playerActor && !monster->isDead())
				enemyOrder.push_back(monster.get());
		for (int n = static_cast<int>(enemyOrder.size()); n > 1; --n)
			std::swap(enemyOrder[n - 1], enemyOrder[randomInt(n)]);
	}

	enemyAttackStarted = false;
	enemyPhase = true;
	updateStatus();
}

void World::finishPlayerTurn()
{
	enemyPhase = false;
	enemyOrder.clear();
	playerMovement = {};
	updateStatus();
	currentLevel->removeDeadActors();
	if (combatTest)
		return;

	if (playerActor->hasFlag(Actor::IsHallucinating))
		currentLevel->colorize();

	if (playerActor->isDead())
	{
		playerActor->setDisguise(L'%');
		playerActor->setColor(Color::Blood);

		return;
	}

	/* monster.c */
	// wanderer: Create a new wandering monster and aim it at the player

	if (--wanderTime <= 0)
	{
		wanderTime = spread(70);

		sf::Vector2i pos;

		do
			pos = currentLevel->findPassableTile();
		while (currentLevel->at(pos).visible);

		auto monster = Actor::createMonster(currentDepth, true);
		monster->setPosition(pos);
		monster->addFlag(Actor::IsRunning);
		currentLevel->attach(std::move(monster));
	}

	// TODO: haste �����϶� ������ �ߵ� ó��

	if (playerActor->isEquipment(Actor::LeftRing, Ring::Search))
		; // playerActor->search();

	else if (playerActor->isEquipment(Actor::LeftRing, Ring::Teleport) && randomInt(50) == 0)
	{
		teleport(*playerActor);
		computeFov();
	}

	if (playerActor->isEquipment(Actor::RightRing, Ring::Search))
		; // playerActor->search();

	else if (playerActor->isEquipment(Actor::RightRing, Ring::Teleport) && randomInt(50) == 0)
	{
		teleport(*playerActor);
		computeFov();
	}
}

void World::startCentaurCombo(const Actor& attacker, std::function<void(int, sf::Time)> strike, std::function<void()> recover)
{
	centaurCombo.emplace(CentaurCombo{&attacker, std::move(strike), std::move(recover), 0, sf::Time::Zero});
	advanceCentaurCombo(sf::Time::Zero);
}

void World::advanceCentaurCombo(sf::Time dt)
{
	if (!centaurCombo)
		return;
	auto& combo = *centaurCombo;
	combo.untilNext -= dt;
	if (combo.untilNext > sf::Time::Zero)
		return;
	if (combo.nextStrike == 3 || playerActor->isDead())
	{
		auto recover = std::move(combo.recover);
		centaurCombo.reset();
		recover();
		return;
	}

	const int strike = combo.nextStrike++;
	const bool last = strike == 2;
	const auto duration = sf::milliseconds(last ? 180 : 85);
	constexpr int betweenStrikesMs = 170;
	const auto pause = sf::milliseconds(last ? 220 : betweenStrikesMs * (strike + 1));
	combo.untilNext = duration + pause;
	combo.strike(strike, duration);
	updateStatus();
}

void World::advanceEnemyPhase()
{
	if (!enemyPhase || charge || centaurCombo || !motions.empty() || attackTime > sf::Time::Zero
		|| damageShakeTime > sf::Time::Zero || rattleDelay > sf::Time::Zero || isArrowFlying())
		return;
	if (delayedEnemyAttack)
	{
		if (enemyAttackDelay == sf::Time::Zero)
		{
			auto attack = std::move(delayedEnemyAttack);
			delayedEnemyAttack = {};
			attack();
		}
		return;
	}
	while (!enemyOrder.empty() && !playerActor->isDead())
	{
		auto& monster = *enemyOrder.back();
		enemyOrder.pop_back();
		if (monster.isDead())
			continue;
		const auto before = monster.getPosition();
		MonsterAction().perform(monster);
		if (delayedEnemyAttack)
		{
			// Play the approach before the attack. Finish from the attack position
			// so an approach that already finished cannot be recorded again.
			recordMotion(monster, before);
			const auto attackPosition = monster.getPosition();
			continueDelayedEnemyAttack([this, &monster, attackPosition] { finishEnemyAction(monster, attackPosition); });
			return;
		}
		finishEnemyAction(monster, before);
		if (charge || centaurCombo || !motions.empty() || attackTime > sf::Time::Zero || damageShakeTime > sf::Time::Zero
			|| rattleDelay > sf::Time::Zero || isArrowFlying())
			return;
	}
	finishPlayerTurn();
}

void World::finishEnemyAction(Actor& monster, sf::Vector2i before)
{
	if (centaurCombo)
	{
		centaurCombo->recover = [this, &monster, before, recover = std::move(centaurCombo->recover)]
		{
			recover();
			finishEnemyAction(monster, before);
		};
		return;
	}
	monster.updateEffects();
	if (playerActor->isRunning() && monster.getType() == Actor::Enemy && !monster.isDead() && isVisible(monster))
		playerActor->setRunning(false);
	updateStatus();
	recordMotion(monster, before);
}

void World::updateStatus()
{
	getStatus().setState(playerActor->getHungryState(), sf::Color::White);
	getStatus().setStats(*playerActor, isDamageFreeTest());
	getStatus().setRegenerationPending(playerActor->regenerationPending());
	getStatus().setDepth(currentDepth);
}

void World::computeFov()
{
	fov.compute(sf::Vector2f(playerActor->getPosition()), fovRange);
	if (!playerActor->hasFlag(Actor::IsBlind))
		currentLevel->applyTemporaryVisibility();
}

void World::reloadFov()
{
	fov.load(*currentLevel);
}

void World::setFovRange(float range)
{
	fovRange = range;
}

float World::getFovRange() const
{
	return fovRange;
}

void World::resetFovRange()
{
	fovRange = 10.f;
}
