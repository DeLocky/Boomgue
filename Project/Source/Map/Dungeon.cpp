#include "Dungeon.hpp"
#include "../World/Level.hpp"
#include "../Utility/Rng.hpp"

#include <algorithm> // min, max
#include <array>

namespace
{
	int odd(int number)
	{
		return number / 2 * 2 + 1;
	}

}

void Dungeon::generateLayout(const Room& startRoom, const Room& centerRoom)
{
	map->rooms.clear();
	map->secretRooms.clear();
	fill(Tile::Wall);

	std::vector<sf::Vector2i> points;

	for (int i = 0; i < 9; ++i)
	{
		int x = rng->getInt(map->width);
		int y = rng->getInt(map->height);

		points.emplace_back(x, y);
	}

	for (int i = 0; i < 5; ++i)
		relaxation(points);

	// Keep the fixed starting room on the first floor.
	if (depth == 1)
	{
		map->rooms.push_back(startRoom);
		carveRoom(startRoom, Tile::Floor);
	}

	if (depth % 5 == 0)
	{
		map->rooms.push_back(centerRoom);
		carveRoom(centerRoom, Tile::Floor);
	}

	for (auto it = points.begin(); it != points.end(); )
	{
		auto& point = *it;

		Room room;
		room.width = odd(rng->rollDice(4, 3));
		room.height = odd(rng->rollDice(3, 3));
		room.left = odd(std::min(std::max(depth == 1 ? 9 : 1, point.x - room.width / 2), map->width - room.width - 2));
		room.top = odd(std::min(std::max(1, point.y - room.height / 2), map->height - room.height - 2));

		point.x = odd(room.left + room.width / 2);
		point.y = odd(room.top + room.height / 2);
		// point.x = odd(room.left + rng->getInt(room.width));
		// point.y = odd(room.top + rng->getInt(room.height));

		if (canCarve(room))
		{
			map->rooms.emplace_back(room);
			carveRoom(room, Tile::Floor);
			++it;
		}

		else
			it = points.erase(it);
	}

	if (depth == 1)
		points.insert(points.begin(), { 11, 12 });

	if (depth % 5 == 0)
		points.insert(points.begin(), {centerRoom.left + centerRoom.width / 2, centerRoom.top + centerRoom.height / 2});

	if (points.empty())
		return;
	connectPoints(points);
	removeWalls();

	// Set room type
	// for (const auto& room : rooms)
	for (auto it = map->rooms.begin(); it != map->rooms.end(); )
	{
		const auto& room = *it;

		if (room != centerRoom && rng->getInt(10) < depth - 1)
		{
			if (rng->getInt(15) == 0) // maze room
			{
				carveRoom(room, Tile::Wall);

				for (int y = room.top; y < room.top + room.height; y += 2)
					for (int x = room.left; x < room.left + room.width; x += 2)
						growMaze(x, y, 35, Tile::Corridor);

				for (int y = room.top - 1; y < room.top + room.height + 1; ++y)
					for (int x = room.left - 1; x < room.left + room.width + 1; ++x)
					{
						if (map->at(x, y).type == Tile::Door)
							map->at(x, y).type = Tile::Corridor;
					}

				it = map->rooms.erase(it);
			}

			// else // dark room
			else if (rng->getInt(5) > 0) // HACK: make dark rooms less
			{
				carveRoom(room, Tile::Corridor);
				++it;
			}
		}

		else
			++it;
	}

}

bool Dungeon::placeStairPassage(const Room& room)
{
	const int x = room.left + room.width / 2;
	const int top = room.top + room.height;
	constexpr int length = 3;
	for (int y = top; y <= top + length; ++y)
		for (int column = x - 1; column <= x + 1; ++column)
		{
			if (!map->isInBounds(column, y))
				return false;
			const auto type = map->at(column, y).type;
			if (type != Tile::Wall && type != Tile::Unused)
				return false;
		}
	carveRoom({x - 1, top, 3, length + 1}, Tile::Wall);
	carveRoom({x, top, 1, length}, Tile::Floor);
	map->setDownStairs({x, top + length - 1});
	return true;
}

void Dungeon::onGenerate()
{
	const Room startRoom(7, 9, 9, 7);
	const bool secretFloor = depth % 5 == 0;
	Room centerRoom;
	do
	{
		if (secretFloor)
			centerRoom = {rng->getInt(1, map->width - 18), rng->getInt(1, map->height - 15), 17, 11};
		generateLayout(startRoom, centerRoom);
	} while (map->rooms.empty() || (secretFloor &&
		(map->rooms.size() < 2 || !placeStairPassage(centerRoom) || !placeSecretRooms())));

	// On secret floors the large room is first, so start in another room.
	const auto& entryRoom = map->rooms[secretFloor ? 1 : 0];
	const auto upStairs = depth == 1 ? sf::Vector2i(10, 12) : findFloor(entryRoom);
	map->setUpStairs(upStairs);

	if (!secretFloor)
		map->setDownStairs(findFloor(map->rooms.back()));

	for (const auto& room : map->rooms)
	{
		int value = 0;

		// Put the gold in
		if (rng->getBool()) // && (!amulet || depth >= max_depth)
		{
			value = rng->getInt(50 + 10 * depth) + 2; // GOLDCALC

			auto gold = Item::createGold(value);
			gold->setPosition(findFloor(room));

			map->attach(std::move(gold));
		}

		// Put the monster in
		if ((depth != 1 || room != startRoom) && rng->getInt(100) < (value > 0 ? 80 : 25))
		{
			sf::Vector2i pos;

			do
				pos = findFloor(room);
			while (map->actorAt(pos));

			auto monster = Actor::createMonster(*rng, depth, false);
			monster->setPosition(pos);
			map->attach(std::move(monster));

			// TODO: give_pack:
		}
	}

	++noFood;

	// if (amulet && depth < max_depth)
		// return;

	placeItems();
	placeTraps();

	if (depth == 1)
	{
		map->at(upStairs).type = Tile::Floor;
	}

}

bool Dungeon::placeSecretRooms()
{
	struct Entrance { sf::Vector2i cell, direction; };
	auto rooms = map->rooms;
	rng->shuffle(rooms);
	for (const auto& room : rooms)
	{
		int exits = 0;
		const auto countExit = [&](int x, int y)
		{
			if (!map->isInBounds(x, y))
				return;
			const auto type = map->at(x, y).type;
			if (type != Tile::Wall && type != Tile::Unused)
				++exits;
		};
		for (int x = room.left; x < room.left + room.width; ++x)
		{
			countExit(x, room.top - 1);
			countExit(x, room.top + room.height);
		}
		for (int y = room.top; y < room.top + room.height; ++y)
		{
			countExit(room.left - 1, y);
			countExit(room.left + room.width, y);
		}
		if (exits != 1)
			continue;
		const int y = room.top + room.height / 2;
		const std::array<Entrance, 2> candidates{{
			{{room.left - 1, y}, {-1, 0}},
			{{room.left + room.width, y}, {1, 0}},
		}};
		const int first = rng->getInt(static_cast<int>(candidates.size()));
		for (std::size_t i = 0; i < candidates.size(); ++i)
		{
			const auto& entrance = candidates[(first + i) % candidates.size()];
			if (map->placeSecretRoom(entrance.cell, entrance.direction))
				return true;
		}
	}
	return false;
}

sf::Vector2i Dungeon::findFloor(const Room& room)
{
	sf::Vector2i pos;

	do
	{
		pos.x = room.left + rng->getInt(room.width);
		pos.y = room.top + rng->getInt(room.height);
	
	} while (map->at(pos).type != Tile::Floor && map->at(pos).type != Tile::Corridor);

	return pos;
}

void Dungeon::addTreasures(const Room& room)
{
	/* new_level.c */
	// treas_room: Add a treasure room

	const int minTreasures = 2;
	const int maxTreasures = 8;

	int spots = (room.width - 2) * (room.height - 2) - minTreasures;

	if (spots > maxTreasures - minTreasures)
		spots = maxTreasures - minTreasures;

	int numItems = rng->getInt(spots) + minTreasures;

	for (int i = 0; i < numItems; ++i)
	{
		sf::Vector2i pos;

		do
			pos = findFloor(room);
		while (map->itemAt(pos));

		auto item = Item::createItem(*rng, noFood);
		item->setPosition(pos);
		map->attach(std::move(item));
	}

	int numMonsters = rng->getInt(spots) + minTreasures;

	if (numMonsters < numItems + 2)
		numMonsters = numItems + 2;

	spots = (room.width - 2) * (room.height - 2);

	if (numMonsters > spots)
		numMonsters = spots;

	// Fill up room with monsters from the next level down
	for (int i = 0; i < numMonsters; ++i)
	{
		// spots = 0; // ?

		sf::Vector2i pos;

		do
			pos = findFloor(room);
		while (map->actorAt(pos));

		auto monster = Actor::createMonster(*rng, depth + 1, false);
		monster->setPosition(pos);
		monster->addFlag(Actor::IsMean);
		map->attach(std::move(monster));
	}
}

void Dungeon::placeItems()
{
	const int TreasureRoom = 15; // TREAS_ROOM 20 > 15
	const int MaxItems = 10; // MAXOBJ 9 > 10

	const int firstTreasureRoom = depth == 1 ? 1 : 0;
	const int eligibleRooms = static_cast<int>(map->rooms.size()) - firstTreasureRoom;
	if (eligibleRooms > 0 && rng->getInt(TreasureRoom) == 0)
		addTreasures(map->rooms[firstTreasureRoom + rng->getInt(eligibleRooms)]);

	for (int i = 0; i < MaxItems; ++i)
	{
		if (rng->getInt(100) < 36)
		{
			sf::Vector2i pos;

			do
			{
				const auto& room = rng->getOne(map->rooms);
				pos = findFloor(room);

			} while (map->itemAt(pos));

			auto item = Item::createItem(*rng, noFood);
			item->setPosition(pos);
			map->attach(std::move(item));
		}
	}
}

void Dungeon::placeTraps()
{
	const int MaxTraps = 10;
	const int firstTrapRoom = depth == 1 ? 1 : 0;
	const int eligibleRooms = static_cast<int>(map->rooms.size()) - firstTrapRoom;

	if (eligibleRooms > 0 && rng->getInt(10) < depth)
	{
		// int numTraps = rng->getInt(depth / 4) + 1;
		int numTraps = 1;

		if (depth >= 4)
			numTraps += rng->getInt(depth / 4);

		if (numTraps > MaxTraps)
			numTraps = MaxTraps;

		for (int i = 0; i < numTraps; ++i)
		{
			sf::Vector2i pos;

			do
			{
				const auto& room = map->rooms[firstTrapRoom + rng->getInt(eligibleRooms)];
				pos = findFloor(room);

			} while (map->trapAt(pos));

			auto type = static_cast<Trap::Type>(rng->getInt(Trap::TrapCount));
			auto trap = std::make_unique<Trap>(type);
			trap->setPosition(pos);
			map->attach(std::move(trap));
		}
	}
}
