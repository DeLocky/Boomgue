#include "MapGenerator.hpp"
#include "../World/Level.hpp"
#include "../Utility/Rng.hpp"
#include "../Utility/Direction.hpp"
#include "../Graphics/Color.hpp"

void MapGenerator::generate(Level& map, Rng& rng, int depth)
{
	this->map = &map;
	this->rng = &rng;
	this->depth = depth;

	onGenerate();

	for (int y = 0; y < map.height; ++y)
		for (int x = 0; x < map.width; ++x)
		{
			Tile& tile = map.at(x, y);

			switch (tile.type)
			{
			case Tile::Unused:
				tile.passable = false;
				tile.transparent = false;
				break;

			case Tile::Wall:
				tile.passable = false;
				tile.transparent = false;
				tile.color = Color::LightGray;
				break;

			case Tile::Floor:
				tile.passable = true;
				tile.transparent = true;
				tile.color = Color::LightGray * sf::Color(100, 100, 100);
				break;

			case Tile::Corridor:
				tile.passable = true;
				tile.transparent = false;
				tile.color = Color::LightGray * sf::Color(100, 100, 100);
				break;

			case Tile::Door:
				tile.passable = true;
				tile.transparent = false;
				tile.color = Color::Brown;
				break;

			case Tile::UpStairs:
			case Tile::DownStairs:
				tile.passable = true;
				tile.transparent = true;
				tile.color = Color::Cyan;
				break;
			}
		}
}

void MapGenerator::fill(Tile::Type tileType)
{
	for (int y = 0; y < map->height; ++y)
		for (int x = 0; x < map->width; ++x)
			map->at(x, y).type = tileType;
}

void MapGenerator::carveRoom(const Room& room, Tile::Type floor)
{
	for (int y = room.top; y < room.top + room.height; ++y)
		for (int x = room.left; x < room.left + room.width; ++x)
			map->at(x, y).type = floor;
}

void MapGenerator::removeWalls()
{
	for (int y = 0; y < map->height; ++y)
		for (int x = 0; x < map->width; ++x)
		{
			if (map->at(x, y).type != Tile::Wall)
				continue;

			bool removeWall = true;

			for (const auto& dir : Direction::All)
			{
				if (map->isInBounds(x + dir.x, y + dir.y) &&
					map->at(x + dir.x, y + dir.y).type != Tile::Wall &&
					// map->at(x + dir.x, y + dir.y).type != Tile::Corridor &&
					// map->at(x + dir.x, y + dir.y).type != Tile::Door &&
					map->at(x + dir.x, y + dir.y).type != Tile::Unused)
				{
					removeWall = false;
					break;
				}
			}

			if (removeWall)
				map->at(x, y).type = Tile::Unused;
		}
}
