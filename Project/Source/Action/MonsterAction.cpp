#include "MonsterAction.hpp"
#include "WalkAction.hpp"
#include "AttackAction.hpp"
#include "../World/World.hpp"
#include "../World/ActorPlayer.hpp"
#include "../World/Items/Ring.hpp"
#include "../Utility/Utility.hpp"
#include "../Utility/Language.hpp"

#include <cmath> // abs
#include <algorithm> // swap
#include <iostream>
#include <functional>

namespace
{
	int range(sf::Vector2i delta)
	{
		return std::max(std::abs(delta.x), std::abs(delta.y));
	}

	bool inKestrelZone(const Level& level, sf::Vector2i nest, sf::Vector2i target)
	{
		constexpr int attackRadius = 5;
		const auto tile = level.at(target).type;
		return range(target - nest) <= attackRadius && level.isInRoom(target)
			&& tile != Tile::Corridor && tile != Tile::Door;
	}

	bool kestrelTargetClose(sf::Vector2i kestrel, sf::Vector2i target)
	{
		return range(target - kestrel) < 3;
	}
}

bool MonsterAction::perform(Actor& actor)
{
	/* chase.c */
	// runners: Make all the running monsters move

	// TODO: �þ�(visible)�� �̿��ϴ� ���� �ƴ϶� ��(room)�� �������� �� ��
	//       �þ߸� �������� �ϴ� ��� �÷��̾ Blind ������ �� ���� �÷��̾ ���� ����
	//       ���� wake�� ���Ͱ� �ൿ�� ���� �ƴ� �÷��̾ �濡 �����ϴ� ������ ȣ���ϵ��� ������ ��
	// NOTE: enter_room > door_open > wake_monster

	const bool kestrel = actor.getChar() == L'K';
	if (kestrel && !getLevel().isInBounds(actor.aiHome))
		actor.aiHome = actor.getPosition();

	if (actor.hasFlag(Actor::SkipTurnAfterWake))
	{
		actor.removeFlag(Actor::SkipTurnAfterWake);
		return true;
	}

	if (actor.hasFlag(Actor::IsImmobilized))
	{
		actor.removeFlag(Actor::IsImmobilized);
		return true;
	}

	if (actor.hasFlag(Actor::NoCommand))
	{
		actor.updateHarmlessSnakeRecovery();
		return true;
	}

	const bool wasAsleep = actor.isAsleep();
	const bool visible = getLevel().at(actor.getPosition()).visible;
	const bool heard = wasAsleep && getWorld().hearsPlayerStep(actor.getPosition());
	const bool reedSnake = actor.hasFlag(Actor::IsHarmlessSnake);
	const bool withinReedRange = reedSnake
		&& range(getWorld().getPlayerActor().getPosition() - actor.getPosition()) <= 4;
	if (kestrel)
	{
		const auto hero = getWorld().getPlayerActor().getPosition();
		if (actor.isAsleep() && heard && inKestrelZone(getLevel(), actor.aiHome, hero)
			&& (kestrelTargetClose(actor.getPosition(), hero) || randomInt(2) == 0))
			actor.addFlag(Actor::IsRunning);
	}
	else if (reedSnake)
	{
		if (heard && withinReedRange)
			actor.addFlag(Actor::IsRunning);
		actor.updateHarmlessSnakeRecovery();
	}
	else if (visible || heard)
		wake(actor, visible, heard);

	if ((wasAsleep && !actor.isAsleep()) || actor.hasFlag(Actor::IsHeld) || !actor.hasFlag(Actor::IsRunning))
		return true;

	if (actor.getChar() == L'R' || actor.getChar() == L'S')
	{
		if (actor.hasFlag(Actor::SnakeEscapeReady))
		{
			runSnakeTactics(actor);
			return true;
		}
		if (!visible)
		{
			if (actor.turnsWaited == 0)
				actor.turnsWaited = 1;
			else
			{
				actor.turnsWaited = 0;
				actor.aiPhase = 0;
				actor.aiDelay = 0;
				actor.destination = {-1, -1};
				actor.removeFlag(Actor::IsRunning);
				actor.removeFlag(Actor::SnakeEscapeReady);
			}
			return true;
		}
		actor.turnsWaited = 0;
		if (reedSnake && !withinReedRange && !actor.hasFlag(Actor::IsFleeingSnake))
		{
			actor.aiPhase = 0;
			return true;
		}
		if (!actor.hasFlag(Actor::IsSlowed) || actor.turn)
			runSnakeTactics(actor);
		actor.turn = !actor.turn;
		return true;
	}

	if (useTactics(actor))
	{
		if (actor.hasFlag(Actor::IsSlowed))
			actor.turn = false;
		return true;
	}

	if (actor.getChar() == L'C' && actor.centaurArrows > 0 && !actor.hasFlag(Actor::CentaurMelee))
	{
		actor.turn = !actor.turn;
		return true;
	}

	move(actor);

	return true;
}

namespace
{
	bool openStep(const Level& level, sf::Vector2i from, sf::Vector2i to)
	{
		const auto open = [&](sf::Vector2i pos) { return level.isInBounds(pos) && level.at(pos).passable; };
		return open(to) && (from.x == to.x || from.y == to.y
			|| open({from.x, to.y}) || open({to.x, from.y}));
	}

	Direction aimDirection(sf::Vector2i from, sf::Vector2i to)
	{
		const auto delta = to - from;
		if (delta.x != 0 && delta.y != 0 && std::abs(delta.x) != std::abs(delta.y))
			return Direction::None;
		return {sign(delta.x), sign(delta.y)};
	}

	bool clearAim(const Level& level, sf::Vector2i from, sf::Vector2i goal, bool projectile = false)
	{
		const auto dir = aimDirection(from, goal);
		if (dir == Direction::None)
			return false;
		for (auto next = from + dir; ; next += dir)
		{
			if (!openStep(level, next - dir, next) || (projectile && !level.at(next).isGround()))
				return false;
			if (next == goal)
				return true;
			if (!projectile && level.actorAt(next))
				return false;
		}
	}

	sf::Vector2i approach(const Level& level, sf::Vector2i start,
		const std::function<bool(sf::Vector2i)>& goal, int searchRadius = 25,
		const std::function<bool(sf::Vector2i, sf::Vector2i)>& canTravel = {})
	{
		struct Node { sf::Vector2i pos, first; };
		std::vector<Node> queue{{start, start}};
		std::vector<bool> visited(level.width * level.height);
		const auto index = [&](sf::Vector2i p) { return p.x + p.y * level.width; };
		visited[index(start)] = true;
		for (std::size_t i = 0; i < queue.size(); ++i)
		{
			const auto node = queue[i];
			for (const auto& dir : Direction::All)
			{
				const auto next = node.pos + dir;
				if (range(next - start) > searchRadius || !openStep(level, node.pos, next)
					|| visited[index(next)] || level.actorAt(next) || (canTravel && !canTravel(node.pos, next)))
					continue;
				const auto first = i == 0 ? next : node.first;
				if (goal(next))
					return first;
				visited[index(next)] = true;
				queue.push_back({next, first});
			}
		}
		return start;
	}
}

bool MonsterAction::useTactics(Actor& actor)
{
	const auto glyph = actor.getChar();
	if (glyph != L'B' && glyph != L'K' && glyph != L'C' && glyph != L'E' && glyph != L'U')
		return false;
	if (actor.hasFlag(Actor::IsCancelled) || actor.hasFlag(Actor::IsConfused))
	{
		actor.aiPhase = 0;
		return false;
	}
	if (actor.hasFlag(Actor::IsSlowed) && !actor.turn)
		return false;

	auto& world = getWorld();
	auto& level = getLevel();
	auto& player = world.getPlayerActor();
	const auto start = actor.getPosition();
	const auto target = player.getPosition();
	const int distance = range(target - start);
	const bool near = distance == 1 && openStep(level, start, target);
	const auto strike = [&actor, &player, target]
	{
		AttackAction(player, aimDirection(actor.getPosition(), target)).perform(actor);
	};

	if (glyph == L'E')
	{
		if (!level.at(start).visible)
			return false;
		const auto adjacent = [&](sf::Vector2i pos)
		{
			const auto delta = target - pos;
			return std::abs(delta.x) + std::abs(delta.y) == 1 && openStep(level, pos, target);
		};
		if (!adjacent(start))
		{
			const int speed = actor.getSpeed();
			for (int step = 0; step < speed && !adjacent(actor.getPosition()); ++step)
			{
				const auto from = actor.getPosition();
				const auto next = approach(level, from, adjacent);
				if (next == from)
					break;
				world.moveAnimated(actor, next);
				if (!level.isInRoom(next))
					break;
			}
			return true;
		}

		const auto direction = aimDirection(start, target);
		const auto peck = [&world, &level, &actor, &player, start, direction]
		{
			AttackAction attack(player, direction);
			attack.perform(actor);
			if (attack.landedHit() || player.isDead())
				return;
			const auto side = randomInt(2) == 0 ? direction.left90() : direction.right90();
			const auto landing = start + direction + side;
			const bool passable = openStep(level, start, landing);
			auto* occupant = passable ? level.actorAt(landing) : nullptr;
			if (passable && !occupant)
				world.animateEmuMiss(actor, landing, direction);
			else
				world.resolveEmuCollision(actor, landing, occupant);
		};
		if (world.shouldDelayEnemyAttack())
			world.delayEnemyAttack(peck);
		else
			peck();
		return true;
	}

	if (glyph == L'K')
	{
		constexpr int retreat = 1;
		constexpr int afterDive = 2;
		constexpr int closeCombat = 3;
		constexpr int readyDive = 4;
		if (actor.aiDelay > 0)
		{
			--actor.aiDelay;
			return true;
		}

		const int nestDistance = range(target - actor.aiHome);
		const bool inAttackZone = inKestrelZone(level, actor.aiHome, target);
		if (actor.aiPhase == readyDive)
			actor.aiPhase = 0;

		bool guardNest = false;
		if (nestDistance == 1 && openStep(level, actor.aiHome, target))
			level.foreachItems([&](Item& item)
			{
				if (item.getPosition() == actor.aiHome && item.isSame(ItemType::Food, Item::kestrelEgg))
					guardNest = true;
			});
		const auto flyTowards = [&](const auto& goal, int searchRadius)
		{
			int steps = 0;
			while (steps < actor.getSpeed() && !goal(actor.getPosition()))
			{
				const auto next = approach(level, actor.getPosition(), goal, searchRadius);
				if (next == actor.getPosition())
					break;
				world.moveAnimated(actor, next);
				++steps;
			}
			return steps;
		};
		const auto returnToNest = [&]
		{
			const auto onNest = [&](sf::Vector2i pos) { return pos == actor.aiHome; };
			return flyTowards(onNest, std::max(level.width, level.height));
		};
		if (guardNest)
		{
			if (start != actor.aiHome)
			{
				const int steps = returnToNest();
				if (actor.getPosition() == actor.aiHome && actor.aiPhase == afterDive)
				{
					actor.aiDelay = 2;
					actor.aiPhase = readyDive;
				}
				else if (inAttackZone && actor.getPosition() == actor.aiHome && steps < 2)
				{
					actor.aiPhase = closeCombat;
					world.delayEnemyAttack(strike);
				}
			}
			else if (inAttackZone)
			{
				actor.aiPhase = closeCombat;
				strike();
			}
			return true;
		}

		if (actor.aiPhase == closeCombat && (!inAttackZone || nestDistance > 3))
			actor.aiPhase = retreat;
		else if (actor.aiPhase != retreat && inAttackZone && nestDistance < 3)
			actor.aiPhase = closeCombat;
		if (!inAttackZone || actor.aiPhase == retreat || actor.aiPhase == afterDive)
		{
			if (start != actor.aiHome)
			{
				if (actor.aiPhase == 0)
					actor.aiPhase = retreat;
				returnToNest();
			}
			if (actor.getPosition() == actor.aiHome)
			{
				actor.aiDelay = actor.aiPhase == afterDive ? 2 : 0;
				actor.aiPhase = actor.aiDelay > 0 ? readyDive : 0;
				if (actor.aiDelay == 0 && !level.at(actor.getPosition()).visible)
					actor.removeFlag(Actor::IsRunning);
			}
			return true;
		}
		const auto towardsHero = [&](sf::Vector2i pos) { return range(target - pos) == 1 && openStep(level, pos, target); };
		const int steps = flyTowards(towardsHero, 25);
		if (steps < 2 && towardsHero(actor.getPosition()))
		{
			if (near)
				strike();
			else
				world.delayEnemyAttack(strike);
			if (actor.aiPhase != closeCombat)
				actor.aiPhase = afterDive;
		}
		return true;
	}

	if (glyph == L'B')
		return runBatTactics(actor);
	if (glyph == L'C')
		return runCentaurTactics(actor);

	constexpr int minimumChargeDistance = 2;
	if (actor.aiPhase == 1)
	{
		actor.aiPhase = 0;
		actor.aiDelay = 1;
		const auto dir = aimDirection(start, actor.aiTarget);
		if (dir == Direction::None || (dir.x != 0 && dir.y != 0)
			|| range(actor.aiTarget - start) < minimumChargeDistance)
			return true;

		world.beginCharge(actor, dir, range(actor.aiTarget - start) + 1, actor.aiTarget, World::ChargeKind::Unicorn);
		return true;
	}

	if (actor.aiDelay > 0)
	{
		--actor.aiDelay;
		return true;
	}

	if (distance < minimumChargeDistance || (start.x != target.x && start.y != target.y)
		|| !clearAim(level, start, target))
		return false;
	actor.aiPhase = 1;
	actor.aiTarget = target;
	message(translate(L"The black unicorn prepares to charge.", L"Чёрный единорог готовится к тарану."),
		sf::Color(247, 201, 100));
	return true;
}

namespace
{
	bool isCorridorTile(const Level& level, sf::Vector2i point)
	{
		const auto type = level.at(point).type;
		return type == Tile::Corridor || type == Tile::Door;
	}

	bool snakeStep(const Level& level, sf::Vector2i from, sf::Vector2i to)
	{
		const bool straight = from.x == to.x || from.y == to.y;
		return openStep(level, from, to)
			&& straight == (isCorridorTile(level, from) || isCorridorTile(level, to));
	}

	sf::Vector2i snakePatrolAnchor(const Level& level, sf::IntRect room, sf::Vector2i hero,
		const std::function<bool(sf::Vector2i)>& safeToPatrol)
	{
		std::vector<sf::Vector2i> exits;
		const auto addExit = [&](sf::Vector2i p)
		{
			if (level.isInBounds(p) && isCorridorTile(level, p))
				exits.push_back(p);
		};
		for (int x = room.left; x < room.left + room.width; ++x)
		{
			addExit({x, room.top - 1});
			addExit({x, room.top + room.height});
		}
		for (int y = room.top; y < room.top + room.height; ++y)
		{
			addExit({room.left - 1, y});
			addExit({room.left + room.width, y});
		}
		if (room.width < 2 || room.height < 2)
			return {-1, -1};
		const auto distanceFromHero = [&](sf::Vector2i point)
		{
			const auto delta = point - hero;
			return delta.x * delta.x + delta.y * delta.y;
		};
		const auto closerToHero = [&](sf::Vector2i left, sf::Vector2i right)
		{
			return distanceFromHero(left) < distanceFromHero(right);
		};
		const int right = room.left + room.width - 2;
		const int bottom = room.top + room.height - 2;
		const std::array<sf::Vector2i, 4> corners{{
			{room.left, room.top}, {right, room.top}, {room.left, bottom}, {right, bottom}
		}};
		const bool hasAlternateExit = exits.size() > 1;
		const auto goal = hasAlternateExit
			? *std::max_element(exits.begin(), exits.end(), closerToHero)
			: *std::max_element(corners.begin(), corners.end(), closerToHero);
		auto best = sf::Vector2i(-1, -1);
		int bestScore = -10000;
		for (int y = room.top; y + 1 < room.top + room.height; ++y)
			for (int x = room.left; x + 1 < room.left + room.width; ++x)
			{
				const sf::Vector2i p(x, y);
				if (!safeToPatrol(p) || !safeToPatrol(p + sf::Vector2i(1, 0))
					|| !safeToPatrol(p + sf::Vector2i(0, 1)) || !safeToPatrol(p + sf::Vector2i(1, 1)))
					continue;
				const int score = range(p - hero) - 4 * (std::abs(p.x - goal.x) + std::abs(p.y - goal.y));
				if (score > bestScore)
				{
					best = p;
					bestScore = score;
				}
			}
		return best;
	}
}

bool MonsterAction::runBatTactics(Actor& bat)
{
	auto& world = getWorld();
	auto& level = getLevel();
	auto& player = world.getPlayerActor();
	const auto start = bat.getPosition();
	const auto hero = player.getPosition();
	const auto delta = hero - start;
	const int gap = range(delta);
	const auto fearStep = [&]
	{
		auto retreat = start;
		for (const auto& step : Direction::Diagonal)
		{
			const auto next = start + step;
			if (lengthSquared(next - hero) > lengthSquared(retreat - hero) && range(next - hero) >= std::max(gap, 2)
				&& openStep(level, start, next) && !level.actorAt(next))
				retreat = next;
		}
		return retreat;
	};

	if (bat.aiPhase == 1)
	{
		const auto retreat = fearStep();
		const auto behind = hero + delta;
		const bool canCross = retreat == start && bat.aiDelay != 0 && gap == 1
			&& openStep(level, start, hero) && openStep(level, hero, behind) && !level.actorAt(behind);
		const auto landing = canCross && randomInt(2) == 0 ? behind : retreat;
		if (landing != start)
		{
			bat.aiPhase = 2;
			bat.turnsWaited = 2;
			bat.aiDelay = 0;
			world.moveAnimated(bat, landing);
		}
		else
		{
			bat.aiPhase = 0;
			bat.aiDelay = 1;
		}
		return true;
	}

	if (bat.aiPhase == 2 && bat.turnsWaited > 0)
	{
		--bat.turnsWaited;
		if (gap < 2)
		{
			world.moveAnimated(bat, fearStep());
			return true;
		}

		const auto radial = start - hero;
		for (const int rotation : {1, -1})
		{
			auto next = start;
			int bestTurn = 0;
			for (const auto& step : Direction::All)
			{
				const auto candidate = start + step;
				const int turn = rotation * (radial.x * step.y - radial.y * step.x);
				if (turn > bestTurn && range(candidate - hero) == gap
					&& openStep(level, start, candidate) && !level.actorAt(candidate))
				{
					next = candidate;
					bestTurn = turn;
				}
			}
			if (next != start)
			{
				world.moveAnimated(bat, next, sf::Vector2f(hero));
				break;
			}
		}
		return true;
	}

	const auto canAttackFrom = [&](sf::Vector2i position)
	{
		return range(hero - position) == 1 && openStep(level, position, hero);
	};
	if (canAttackFrom(start))
	{
		AttackAction(player, aimDirection(start, hero)).perform(bat);
		bat.aiPhase = 1;
		return true;
	}
	if (bat.aiPhase == 2)
	{
		for (int step = 0; step < bat.getSpeed() && !canAttackFrom(bat.getPosition()); ++step)
		world.moveAnimated(bat, approach(level, bat.getPosition(), canAttackFrom));
		return true;
	}
	return false;
}

void MonsterAction::runSnakeTactics(Actor& actor)
{
	constexpr int chaseDistance = 2;
	constexpr int warningDistance = chaseDistance + 1;
	constexpr int patrolDistance = 5;
	auto& world = getWorld();
	auto& level = getLevel();
	auto& player = world.getPlayerActor();
	const auto start = actor.getPosition();
	const auto hero = player.getPosition();
	const int distance = range(hero - start);
	const bool near = distance == 1 && openStep(level, start, hero);
	if (actor.hasFlag(Actor::NoMove))
	{
		actor.addEffect(Actor::NoMove, -1);
		if (actor.hasFlag(Actor::SnakeEscapeReady))
		{
			actor.removeFlag(Actor::SnakeEscapeReady);
			world.beginSnakeEscape(actor, Direction::None, Direction::None, 0);
		}
		return;
	}

	std::vector<sf::Vector2i> otherEnemies;
	level.foreachActors([&](Actor& other)
	{
		if (!other.isDead() && other.getType() == Actor::Enemy && other.getChar() != L'R' && other.getChar() != L'S')
			otherEnemies.push_back(other.getPosition());
	});
	const auto safeDistance = [&](sf::Vector2i pos)
	{
		return std::none_of(otherEnemies.begin(), otherEnemies.end(),
			[&](sf::Vector2i enemy) { return range(pos - enemy) < 2; });
	};
	const auto travel = [&](sf::Vector2i from, sf::Vector2i to)
	{
		const bool hunting = actor.aiDelay != 0 && !actor.hasFlag(Actor::IsConfused);
		return snakeStep(level, from, to) && (hunting || !isCorridorTile(level, to)) && safeDistance(to);
	};
	const bool harmless = actor.hasFlag(Actor::IsHarmlessSnake);
	if (harmless && !actor.hasFlag(Actor::IsFleeingSnake))
	{
		const bool wasCircling = actor.aiPhase == 1;
		actor.aiPhase = distance < 4 ? 1 : 0;
		if (distance >= 4 && !wasCircling)
			return;

		const auto room = level.roomAt(start);
		const auto safeTile = [&](sf::Vector2i pos)
		{
			const auto* occupant = level.actorAt(pos);
			return room.contains(pos) && level.at(pos).passable && safeDistance(pos)
				&& (!occupant || occupant == &actor);
		};
		const auto approachStraight = [&]
		{
			auto next = start;
			for (const auto& direction : Direction::Cardinal)
			{
				const auto candidate = start + direction;
				if (candidate != hero && lengthSquared(candidate - hero) < lengthSquared(next - hero)
					&& safeTile(candidate))
					next = candidate;
			}
			world.moveAnimated(actor, next);
		};
		const auto orbitStep = [&](sf::Vector2i center, const auto& ring, const auto& canStep)
		{
			const auto current = std::find(ring.begin(), ring.end(), start - center);
			if (current == ring.end())
				return;
			const auto count = static_cast<std::ptrdiff_t>(ring.size());
			const auto index = current - ring.begin();
			for (const auto offset : {1, -1})
			{
				const auto next = center + ring[(index + count + offset) % count];
				if (safeTile(next) && canStep(start, next))
				{
					world.moveAnimated(actor, next, sf::Vector2f(center));
					return;
				}
			}
		};
		const auto& smallRing = Direction::Cardinal;
		if (distance <= 2)
		{
			actor.aiHome = {-1, -1};
			if (distance == 1)
			{
				orbitStep(hero, Direction::All, [&](sf::Vector2i from, sf::Vector2i to)
				{
					return openStep(level, from, to) && !isCorridorTile(level, to);
				});
			}
			else
			{
				const auto next = approach(level, start, [&](sf::Vector2i pos) { return range(pos - hero) == 1; },
					25, [&](sf::Vector2i from, sf::Vector2i to) { return safeTile(to) && travel(from, to); });
				actor.setPosition(next);
			}
			if (actor.getPosition() == start)
				approachStraight();
			return;
		}

		const auto validLoop = [&](sf::Vector2i center)
		{
			if (std::find(smallRing.begin(), smallRing.end(), start - center) == smallRing.end())
				return false;
			for (size_t i = 0; i < smallRing.size(); ++i)
			{
				const auto from = center + smallRing[i];
				const auto next = center + smallRing[(i + 1) % smallRing.size()];
				if (range(next - hero) > 4 || !safeTile(next) || !travel(from, next))
					return false;
			}
			return true;
		};
		if (!validLoop(actor.aiHome))
		{
			actor.aiHome = {-1, -1};
			if (distance >= 4)
				return;
			int bestDistance = -1;
			for (const auto& offset : smallRing)
			{
				const auto center = start - offset;
				const int score = lengthSquared(center - hero);
				if (validLoop(center) && score > bestDistance)
				{
					bestDistance = score;
					actor.aiHome = center;
				}
			}
		}
		if (validLoop(actor.aiHome))
		{
			actor.aiPhase = 1;
			orbitStep(actor.aiHome, smallRing, travel);
		}
		else
			approachStraight();
		return;
	}
	if (harmless)
	{
		actor.aiPhase = 0;
		const auto room = level.roomAt(start);
		const auto distanceSquared = [&](sf::Vector2i pos)
		{
			const auto delta = pos - hero;
			return delta.x * delta.x + delta.y * delta.y;
		};
		const int currentDistance = distanceSquared(start);
		const auto goesAway = [&](sf::Vector2i from, sf::Vector2i to)
		{
			return range(to - hero) >= range(from - hero) && distanceSquared(to) >= distanceSquared(from);
		};
		if (actor.hasFlag(Actor::SnakeEscapeReady))
		{
			actor.removeFlag(Actor::SnakeEscapeReady);
			Direction rollDirection, jumpDirection;
			int bestSteps = -1;
			int bestDistance = currentDistance;
			const auto safeStep = [&](sf::Vector2i from, sf::Vector2i to)
			{
				return room.contains(to) && openStep(level, from, to) && !level.actorAt(to)
					&& safeDistance(to) && distanceSquared(to) > currentDistance
					&& goesAway(from, to);
			};
			for (const auto& roll : Direction::All)
			{
				if (roll.y == 0)
					continue;
				const auto rolled = start + roll;
				if (!safeStep(start, rolled))
					continue;
				for (const auto& jump : Direction::All)
				{
					int steps = 0;
					auto landing = rolled;
					while (steps < 2 && safeStep(landing, landing + jump))
					{
						landing += jump;
						++steps;
					}
					const int endDistance = distanceSquared(landing);
					if (steps > bestSteps || (steps == bestSteps && endDistance > bestDistance))
					{
						rollDirection = roll;
						jumpDirection = jump;
						bestSteps = steps;
						bestDistance = endDistance;
					}
				}
			}
			actor.aiPhase = 0;
			if (bestSteps < 0)
				world.beginSnakeEscape(actor, Direction::None, Direction::None, 0);
			else
				world.beginSnakeEscape(actor, rollDirection, jumpDirection, bestSteps);
			return;
		}
		// Once threatened, pick a shelter and stop there instead of circling.
		if (room.width == 0)
			return;
		const int right = room.left + room.width - 1;
		const int bottom = room.top + room.height - 1;
		const std::array<sf::Vector2i, 4> corners{{
			{room.left, room.top}, {right, room.top}, {room.left, bottom}, {right, bottom}
		}};
		auto shelter = start;
		int bestScore = -10000;
		for (const auto& corner : corners)
		{
			const auto* occupant = level.actorAt(corner);
			if (!level.at(corner).passable || !safeDistance(corner) || (occupant && occupant != &actor))
				continue;
			const int score = distanceSquared(corner);
			if (score > bestScore)
			{
				bestScore = score;
				shelter = corner;
			}
		}
		if (room.contains(actor.aiTarget) && level.at(actor.aiTarget).passable && safeDistance(actor.aiTarget)
			&& (actor.aiTarget == start || !level.actorAt(actor.aiTarget)))
			shelter = actor.aiTarget;
		else
			actor.aiTarget = shelter;
		const auto manhattan = [&](sf::Vector2i pos)
		{
			const auto delta = pos - shelter;
			return std::abs(delta.x) + std::abs(delta.y);
		};
		// A diagonal-only move preserves parity, so some corners are one cell out of reach.
		const int reach = manhattan(start) % 2;
		const auto away = [&](sf::Vector2i from, sf::Vector2i to)
		{
			return room.contains(to) && travel(from, to) && goesAway(from, to);
		};
		const bool trappedNearby = distance <= 2 && std::none_of(Direction::All.begin(), Direction::All.end(),
			[&](const auto& direction)
			{
				const auto tile = start + direction;
				return distanceSquared(tile) > currentDistance && away(start, tile) && !level.actorAt(tile);
			});
		const auto delta = start - hero;
		const sf::Vector2i behind = start + sf::Vector2i(sign(delta.x), sign(delta.y));
		if (trappedNearby && (!room.contains(behind) || !openStep(level, start, behind)))
		{
			actor.aiPhase = 2;
			return;
		}

		auto next = start;
		if (manhattan(start) > reach)
		{
			next = approach(level, start, [&](sf::Vector2i pos) { return manhattan(pos) <= reach; }, 25, away);
			if (next == start)
				next = approach(level, start, [&](sf::Vector2i pos) { return distanceSquared(pos) > currentDistance; }, 25, away);
			actor.setPosition(next);
		}
		if (next == start && trappedNearby)
			actor.aiPhase = 2;
		return;
	}

	const auto stepAway = [&](bool avoidHero)
	{
		std::vector<sf::Vector2i> choices;
		for (const auto& dir : Direction::All)
		{
			const auto next = start + dir;
			if (travel(start, next) && !level.actorAt(next)
				&& (!avoidHero || range(next - hero) >= range(start - hero)))
				choices.push_back(next);
		}
		if (!choices.empty())
			actor.setPosition(choices[randomInt(static_cast<int>(choices.size()))]);
	};
	if (actor.hasFlag(Actor::IsConfused))
	{
		actor.aiPhase = 0;
		stepAway(false);
		if (randomInt(20) == 0)
			actor.removeFlag(Actor::IsConfused);
		return;
	}

	const auto bite = [&] { AttackAction(player, aimDirection(start, hero)).perform(actor); };
	if (distance <= chaseDistance)
		actor.aiDelay = 1;
	if (actor.getChar() == L'R' && !actor.hasFlag(Actor::IsCancelled))
	{
		if (actor.aiPhase == 1)
		{
			actor.aiPhase = 0;
			if (near && hero == actor.aiTarget)
				bite();
			return;
		}
		if (near)
		{
			actor.aiTarget = hero;
			actor.aiPhase = 1;
			world.animateRattle();
			message(translate(L"The rattlesnake rattles. Step away!", L"Гремучая змея трещит хвостом. Отойди!"), sf::Color(247, 201, 100));
			return;
		}
	}
	if (near)
	{
		actor.aiPhase = 0;
		bite();
		return;
	}

	if (actor.aiDelay == 0 && distance == warningDistance)
	{
		if (actor.aiPhase != 2)
			world.animateRattle();
		actor.aiPhase = 2;
		if (!safeDistance(start))
			stepAway(true);
		return;
	}
	actor.aiPhase = 0;
	if (actor.aiDelay == 0)
	{
		const auto room = level.roomAt(start);
		const auto safeToPatrol = [&](sf::Vector2i pos)
		{
			const auto* occupant = level.actorAt(pos);
			return room.contains(pos) && range(pos - hero) >= patrolDistance && safeDistance(pos)
				&& level.at(pos).passable && (!occupant || occupant == &actor);
		};
		const std::array<sf::Vector2i, 4> corners{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};
		if (!std::all_of(corners.begin(), corners.end(), [&](sf::Vector2i offset)
			{ return safeToPatrol(actor.aiHome + offset); }))
			actor.aiHome = snakePatrolAnchor(level, room, hero, safeToPatrol);
		if (!level.isInBounds(actor.aiHome))
		{
			stepAway(true);
			return;
		}
		const auto index = std::find(corners.begin(), corners.end(), start - actor.aiHome);
		if (index != corners.end())
		{
			const auto next = actor.aiHome + corners[(index - corners.begin() + 1) % corners.size()];
			world.moveAnimated(actor, next, sf::Vector2f(actor.aiHome) + sf::Vector2f(0.5f, 0.5f));
			return;
		}
		const auto next = approach(level, start, [&](sf::Vector2i cell)
		{
			return std::find(corners.begin(), corners.end(), cell - actor.aiHome) != corners.end();
		}, 25, [&](sf::Vector2i from, sf::Vector2i to)
		{
			return travel(from, to) && range(to - hero) >= std::max(patrolDistance, distance - 1);
		});
		if (next == start)
		{
			actor.aiHome = {-1, -1};
			stepAway(true);
		}
		else
			actor.setPosition(next);
		return;
	}

	const auto next = approach(level, start, [&](sf::Vector2i cell)
	{
		return range(hero - cell) == 1 && openStep(level, cell, hero);
	}, 25, travel);
	if (next == start && !safeDistance(start))
		stepAway(false);
	else
		actor.setPosition(next);
}

bool MonsterAction::runCentaurTactics(Actor& actor)
{
	constexpr int reach = 8;
	constexpr unsigned int ranForward = 1;
	auto& world = getWorld();
	auto& level = getLevel();
	auto& player = world.getPlayerActor();
	const auto start = actor.getPosition();
	const auto target = player.getPosition();
	const int gap = range(target - start);

	const auto canShoot = [&](sf::Vector2i from, sf::Vector2i to)
	{
		return (from.x == to.x || from.y == to.y) && range(to - from) <= reach
			&& clearAim(level, from, to, true);
	};
	const auto fire = [&](sf::Vector2i aim)
	{
		const auto dir = aimDirection(start, aim);
		if (dir.x != 0 && dir.y != 0)
			return false;
		std::vector<sf::Vector2i> path;
		for (auto pos = start + dir; dir != Direction::None && openStep(level, pos - dir, pos)
			&& level.at(pos).isGround(); pos += dir)
			path.push_back(pos);
		if (path.empty())
			return false;
		--actor.centaurArrows;
		world.fireArrow(std::move(path), actor, dir, Actor::centaurArrow.roll());
		return true;
	};
	const auto moveToward = [&](const auto& goal)
	{
		const auto next = approach(level, start, goal);
		if (next == start)
			return;
		world.moveAnimated(actor, next);
		if (gap >= 6 && !(actor.centaurMoves & ranForward) && !goal(next))
		{
			const auto second = approach(level, next, goal);
			if (second != next)
			{
				world.moveAnimated(actor, second);
				actor.centaurMoves |= ranForward;
			}
		}
	};
	if (actor.aiPhase == 2)
	{
		actor.aiPhase = 0;
		const auto dir = aimDirection(start, actor.aiTarget);
		if ((dir.x == 0) != (dir.y == 0))
		{
			actor.aiDelay = 0;
			world.beginCharge(actor, dir, 2, actor.aiTarget, World::ChargeKind::Centaur);
		}
		return true;
	}

	const auto meleeTile = [&](sf::Vector2i pos)
	{
		return range(target - pos) == 1 && openStep(level, pos, target);
	};
	constexpr int minBowDistance = 3;
	constexpr int maxRepositionTurns = 2;
	if (!actor.hasFlag(Actor::CentaurMelee))
	{
		if (actor.centaurArrows > 0 && gap >= minBowDistance)
		{
			actor.aiPhase = 0;
			if (canShoot(start, target) && fire(target))
			{
				actor.aiDelay = 0;
				return true;
			}

			if (actor.aiDelay < maxRepositionTurns)
			{
				const auto firingTile = [&](sf::Vector2i pos)
				{
					return range(target - pos) >= minBowDistance && canShoot(pos, target);
				};
				const auto keepDistance = [&](sf::Vector2i from, sf::Vector2i to)
				{
					return range(to - target) >= range(from - target)
						&& lengthSquared(to - target) >= lengthSquared(from - target);
				};
				const auto next = approach(level, start, firingTile, reach, keepDistance);
				world.moveAnimated(actor, next);
				if (++actor.aiDelay == maxRepositionTurns && !firingTile(next))
				{
					actor.addFlag(Actor::CentaurMelee);
					actor.aiDelay = 0;
				}
				return true;
			}
		}

		actor.addFlag(Actor::CentaurMelee);
		actor.aiDelay = 0;
	}
	actor.aiPhase = 0;
	const auto dir = aimDirection(start, target);
	const bool straight = (dir.x == 0) != (dir.y == 0);
	if (actor.aiDelay >= 2 && straight && gap <= 2 && clearAim(level, start, target))
	{
		actor.aiDelay = 0;
		world.beginCharge(actor, dir, 2, target, World::ChargeKind::Centaur);
		return true;
	}
	actor.aiDelay = std::min(actor.aiDelay + 1, 2);
	if (!meleeTile(start))
	{
		moveToward(meleeTile);
		return true;
	}
	const auto counter = [&world, &actor, &player, &level, start, target, dir, straight]
	{
		const bool idleDefender = !player.hasFlag(Actor::IsRunning);
		world.startCentaurCombo(actor,
			[&actor, &player, dir, idleDefender](int strike, sf::Time animation)
			{
				AttackAction(player, dir).performComboStrike(actor, strike, animation, idleDefender);
			},
			[&actor, &player, &level, start, target, dir, straight]
			{
				const auto behind = start - dir;
				if (actor.aiDelay == 2 && !player.isDead() && straight
					&& openStep(level, start, behind) && !level.actorAt(behind))
				{
					actor.setPosition(behind);
					actor.aiPhase = 2;
					actor.aiTarget = target;
					MonsterAction().message(translate(L"The centaur backs up to dash!", L"Кентавр отступает перед рывком!"), sf::Color(247, 201, 100));
				}
			});
	};
	if (world.shouldDelayEnemyAttack())
		world.delayEnemyAttack(counter);
	else
		counter();
	return true;
}

void MonsterAction::wake(Actor& actor, bool visible, bool heard)
{
	/* monsters.c */
	// wake_monster: What to do when the hero steps next to a monster

	auto& player = getWorld().getPlayerActor();

	if (heard &&
		!actor.hasFlag(Actor::IsRunning) && !actor.hasFlag(Actor::IsHeld) &&
		(actor.getChar() == L'C' || (actor.hasFlag(Actor::IsMean) && randomInt(3) > 0)))
	{
		actor.addFlag(Actor::IsRunning);
		std::wcout << actor.getTheName() << " noticed you.\n";
		return;
	}

	if (!visible)
		return;

	if (actor.getChar() == L'M' && actor.hasFlag(Actor::IsRunning) &&
		!actor.hasFlag(Actor::IsFound) && !actor.hasFlag(Actor::IsCancelled) &&
		!player.hasFlag(Actor::IsBlind) && !player.hasFlag(Actor::IsHallucinating))
	{
		actor.addFlag(Actor::IsFound);

		if (!player.resistCheck(Actor::Magic))
		{
			player.addEffect(Actor::IsConfused, spread(20)); // HUHDURATION 20

			message(L"{0}'s gaze has confused you.", { actor });
			playSound(SoundID::Confusion);
		}

#ifdef _DEBUG
		else
			std::wcout << L"you resisted " << actor.getTheName() << L"'s gaze.\n";
#endif
	}

	if (heard && actor.hasFlag(Actor::IsGreed) && !actor.hasFlag(Actor::IsRunning))
	{
		actor.addFlag(Actor::IsRunning);

		/*
		// TODO:
		// Let greedy ones guard gold
		if (proom->r_goldval)
			tp->t_dest = &proom->r_gold;
		else
			tp->t_dest = &hero;
		*/
	}
}

bool MonsterAction::move(Actor& actor)
{
	// move_monst: Execute a single turn of running for a monster

	const auto start = actor.getPosition();
	if ((!actor.hasFlag(Actor::IsSlowed) || actor.turn) && !chase(actor))
		return false;

	const auto& hero = getWorld().getPlayerActor();
	const bool moved = actor.getPosition() != start;
	if (moved && actor.getSpeed() == 2 && !actor.hasFlag(Actor::IsHasted)
		&& lengthSquared(hero.getPosition() - actor.getPosition()) >= 3)
		chase(actor);

	if (actor.hasFlag(Actor::IsHasted))
	{
		if (getWorld().continueDelayedEnemyAttack([&actor]
			{
				MonsterAction action;
				if (!action.getWorld().getPlayerActor().isDead() && action.chase(actor))
					actor.turn = !actor.turn;
			}))
			return true;
		if (!chase(actor))
			return false;
	}

	actor.turn ^= true;

	return true;
}

bool MonsterAction::chase(Actor& actor)
{
	// do_chase: Make one thing chase another

	// NOTE: This is not Rogue's algorithm

	// REMOVE:
	Level& level = getLevel();
	auto& player = getWorld().getPlayerActor();

	const sf::Vector2i& pos = actor.getPosition();
	const Tile& tile = level.at(pos);
	//

	if (tile.visible)
	{
		actor.destination = player.getPosition();
		actor.turnsWaited = 0;

		return moveToDestination(actor);
	}

	if (actor.turnsWaited >= 6)
		return moveRandom(actor);

	else // <= 5
	{
		bool result = false;

		if (hasDestination(actor))
		{
			if (actor.destination == pos)
			{
				actor.destination = { -1, -1 };

				result = moveForward(actor);
			}

			else
				result = moveToDestination(actor);
		}

		else
		{
			if (level.isInRoom(pos))
			{
				actor.destination = level.findRandomDoor(pos);

				if (hasDestination(actor))
					result = moveToDestination(actor);
				else
					result = moveForward(actor);
			}

			else if (tile.type == Tile::Door)
			{
				actor.destination = level.findRandomDoor(pos);

				if (hasDestination(actor))
					result = moveForward(actor); // moveToDestination(actor);
				else
					result = moveBackward(actor);
			}

			else // Corridor
				result = moveForward(actor);
		}

		if (result)
			actor.turnsWaited = 0;
		else if (actor.turnsWaited == 5)
			return moveRandom(actor);
		else
			++actor.turnsWaited;

		return result;
	}

	std::cout << "MonsterAction::chase() - bug?\n";
	return false;
}

bool MonsterAction::hasDestination(Actor& actor) const
{
	return getLevel().isInBounds(actor.destination);
}

bool MonsterAction::moveToDestination(Actor& actor)
{
	auto dir = getNextDir(actor.getPosition(), actor.destination);

	return std::make_unique<WalkAction>(dir)->perform(actor);
}

bool MonsterAction::moveForward(Actor& actor)
{
	auto dir = actor.lastDir;

	if (dir == Direction::None)
		dir = Direction::All[randomInt(8)];

	return std::make_unique<WalkAction>(dir)->perform(actor);
}

bool MonsterAction::moveBackward(Actor& actor)
{
	actor.turnsWaited = 0;

	auto dir = actor.lastDir;

	if (dir == Direction::None)
		dir = Direction::All[randomInt(8)];
	else
		dir = -dir;

	return std::make_unique<WalkAction>(dir)->perform(actor);
}

bool MonsterAction::moveRandom(Actor& actor)
{
	actor.destination = { -1, -1 };

	if (getLevel().isInRoom(actor.getPosition()))
	{
		actor.lastDir = Direction::All[randomInt(8)];
		actor.turnsWaited = (actor.turnsWaited + 1) % 8;

		return moveForward(actor);
		
		/*
		actor.destination = level.findRandomDoor(pos);
		actor.turnsWaited = (actor.turnsWaited + 1) % 8;

		if (hasDestination(actor))
			return moveToDestination(actor);
		else
			return moveForward(actor);
		*/
	}

	else
	{
		// TODO: �̵� ������ ���� �߿��� ����?
		actor.lastDir = Direction::All[randomInt(8)];

		if (moveForward(actor))
		{
			actor.turnsWaited = 5;
			return true;
		}

		else
		{
			actor.turnsWaited = 6;
			return false;
		}
	}

	return false;
}

Direction MonsterAction::getNextDir(const sf::Vector2i& from, const sf::Vector2i& to) const
{
	sf::Vector2i delta = to - from;
	sf::Vector2i primaryIncrement(sign(delta.x), 0);
	sf::Vector2i secondaryIncrement(0, sign(delta.y));
	int primary = std::abs(delta.x);
	int secondary = std::abs(delta.y);

	if (secondary > primary)
	{
		std::swap(primary, secondary);
		std::swap(primaryIncrement, secondaryIncrement);
	}

	Direction dir;
	int error = 0;

	dir += primaryIncrement;
	error += secondary;

	if (error * 2 >= primary)
	{
		dir += secondaryIncrement;
		error -= primary;
	}

	return dir;
}
