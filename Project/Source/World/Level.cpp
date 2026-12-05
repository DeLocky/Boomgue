#include "Level.hpp"
#include "Items/Weapon.hpp"
#include "Items/Armor.hpp"
#include "../Game/Bestiary.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../Graphics/Color.hpp"
#include "../Utility/Rng.hpp"
#include "../Utility/Utility.hpp"

// REMOVE:
#include "World.hpp" 
#include "ActorPlayer.hpp"
#include "../Game/Console.hpp"
//

#include <algorithm> // find_if, remove_if
#include <functional> // mem_fn
#include <cassert>
#include <cstdlib>

namespace
{
	// Used for hallucination effect
	const std::vector<sf::Color> randomColors =
	{
		/* Color::Black, */ Color::DarkViolet, Color::DarkBlue, Color::DarkGray,
		Color::DarkBrown, Color::DarkGreen, Color::Red, Color::Gray,
		Color::Blue, Color::Brown, Color::LightGray, Color::Green,
		Color::Pink, Color::Cyan, Color::Yellow, Color::White
	};

	const sf::Time secondsPerTick = sf::seconds(0.5f);
}

int Level::biomeIndex(int depth)
{
	return std::clamp((depth - 1) / 5, 0, 4);
}

sf::IntRect Level::roomArea() const
{
	// On larger maps reserve terrain for the camera and future scenery.
	const int horizontalMargin = std::clamp((width - 108) / 2, 10, 30);
	const int verticalMargin = std::clamp((height - 32) / 2, 7, 12);
	return {horizontalMargin, verticalMargin, width - 2 * horizontalMargin, height - 2 * verticalMargin};
}

bool Level::placeSecretRoom(sf::Vector2i entrance, sf::Vector2i direction)
{
	if (!isInBounds(entrance) || at(entrance).type != Tile::Wall)
		return false;

	const sf::Vector2i sideways(-direction.y, direction.x);
	const auto area = roomArea();
	for (const auto& neighbor : {entrance + sideways, entrance - sideways})
		if (!isInBounds(neighbor) || (at(neighbor).type != Tile::Wall && at(neighbor).type != Tile::Unused))
			return false;
	for (int depth = 1; depth <= 4; ++depth)
		for (int offset = -3; offset <= 3; ++offset)
		{
			const auto cell = entrance + direction * depth + sideways * offset;
			if (!isInBounds(cell))
				return false;

			if (depth < 4 && std::abs(offset) < 3 && !area.contains(cell))
				return false;

			const auto type = at(cell).type;
			if (type != Tile::Wall && type != Tile::Unused)
				return false;
		}

	const auto footprint = [](sf::Vector2i pos, sf::Vector2i dir)
	{
		const sf::Vector2i side(-dir.y, dir.x);
		const auto a = pos - side * 3;
		const auto b = pos + dir * 4 + side * 3;
		return sf::IntRect(std::min(a.x,b.x), std::min(a.y,b.y),
			std::abs(a.x-b.x)+1, std::abs(a.y-b.y)+1);
	};
	for (const auto& other : secretRooms)
		if (footprint(entrance,direction).intersects(footprint(other.entrance,other.direction)))
			return false;
	secretRooms.push_back({ entrance, direction });
	return true;
}

bool Level::revealSecretEntrances()
{
	secretSightTime = sf::seconds(8.f);
	return !secretRooms.empty();
}

bool Level::openSecretRoom(sf::Vector2i entrance)
{
	const auto found = std::find_if(secretRooms.begin(), secretRooms.end(),
		[entrance](const auto& room) { return room.entrance == entrance; });
	if (found == secretRooms.end())
		return false;

	const auto direction = found->direction;
	const sf::Vector2i sideways(-direction.y, direction.x);
	const auto floorColor = Color::LightGray * sf::Color(100, 100, 100);
	const auto carveFloor = [this, floorColor](sf::Vector2i cell)
	{
		auto& tile = at(cell);
		tile.type = Tile::Floor;
		tile.color = floorColor;
		tile.passable = true;
		tile.transparent = true;
	};

	carveFloor(entrance);
	for (int depth = 1; depth <= 4; ++depth)
		for (int offset = -3; offset <= 3; ++offset)
		{
			const auto cell = entrance + direction * depth + sideways * offset;
			if (depth < 4 && offset > -3 && offset < 3)
				carveFloor(cell);
			else if (at(cell).type == Tile::Unused)
			{
				at(cell).type = Tile::Wall;
				at(cell).color = Color::LightGray;
			}
		}

	const auto corner = entrance + direction - sideways * 2;
	const auto opposite = entrance + direction * 3 + sideways * 2;
	rooms.emplace_back(std::min(corner.x, opposite.x), std::min(corner.y, opposite.y),
		std::abs(corner.x - opposite.x) + 1, std::abs(corner.y - opposite.y) + 1);

	const auto place = [&](Item::Ptr item, int offset)
	{
		item->setPosition(entrance + direction * 2 + sideways * offset);
		attach(std::move(item));
	};
	const auto bombType = rng.getBool() ? ItemType::SmallBomb : ItemType::Bomb;
	auto bombs = Item::createItem(bombType, 0);
	bombs->setCount(rng.getInt(1, 3));
	place(std::move(bombs), -2);
	const auto weaponType = rng.getBool() ? Weapon::Sword : Weapon::TwoSword;
	const int hitBonus = rng.getInt(2, 4);
	const int damageBonus = rng.getInt(2, 4);
	place(Weapon::createWeapon(weaponType, hitBonus, damageBonus), -1);
	place(Item::createGold(rng.getInt(15, 60)), 0);
	const int armorType = rng.getInt(Armor::ChainMail, Armor::PlateMail);
	const int enchantment = rng.getInt(1, 3);
	place(Armor::createArmor(armorType, enchantment), 1);
	if (rng.getBool())
	{
		int noFood = 0;
		place(Item::createItem(rng, noFood), 2);
	}
	secretRooms.erase(found);
	return true;
}

Level::Level(Rng& rng, int width, int height)
	: Map(width, height)
	, rng(rng)
{
}

#include "../World/Items/Ring.hpp"

void Level::attach(Actor::Ptr actor)
{
	if (actor->getType() == Actor::Enemy && actor->getChar() == L'K' && !isInBounds(actor->aiHome))
	{
		actor->aiHome = actor->getPosition();
		const auto* item = itemAt(actor->aiHome);
		if (!item || !item->isSame(ItemType::Food, Item::kestrelEgg))
		{
			auto egg = Item::createItem(ItemType::Food, Item::kestrelEgg);
			auto clutchRng = rng;
			egg->setCount(1 + (clutchRng.getInt(3) + actor->aiHome.x + actor->aiHome.y) % 3);
			egg->setPosition(actor->aiHome);
			attach(std::move(egg));
		}
	}
	// REMOVE: static �Լ��� createMonster �Լ��� ����ؼ� �̰����� �ӽ÷� ó��
	if (actor->getType() == Actor::Enemy && getWorld().getPlayerActor().hasRing(Ring::Aggravate))
		actor->wakeFromNoise();

	actors.emplace_back(std::move(actor));
}

Actor::Ptr Level::detach(Actor& actor)
{
	auto found = std::find_if(actors.begin(), actors.end(), [&] (const auto& a) { return a.get() == &actor; });
	assert(found != actors.end());

	auto result = std::move(*found);
	actors.erase(found);

	return result;
}

void Level::attach(Item::Ptr item)
{
	items.emplace_back(std::move(item));
}

Item::Ptr Level::detach(Item& item)
{
	auto found = std::find_if(items.begin(), items.end(), [&] (const auto& i) { return i.get() == &item; });
	assert(found != items.end());

	auto result = std::move(*found);
	items.erase(found);

	return result;
}

void Level::attach(Trap::Ptr trap)
{
	traps.emplace_back(std::move(trap));
}

Trap::Ptr Level::detach(Trap& trap)
{
	auto found = std::find_if(traps.begin(), traps.end(), [&] (const auto& t) { return t.get() == &trap; });
	assert(found != traps.end());

	auto result = std::move(*found);
	traps.erase(found);

	return result;
}

Actor* Level::actorAt(const sf::Vector2i& pos) const
{
	for (const auto& actor : actors)
	{
		if (actor->getPosition() == pos)
			return actor.get();
	}

	return nullptr;
}

Item* Level::itemAt(const sf::Vector2i& pos) const
{
	// NOTE: If there're more than 2 items, pick up the top
	for (auto it = items.rbegin(); it != items.rend(); ++it)
	{
		if ((*it)->getPosition() == pos)
			return (*it).get();
	}

	return nullptr;
}

void Level::foreachActors(std::function<void(Actor&)> function)
{
	for (auto& actor : actors)
		function(*actor);
}

void Level::foreachItems(std::function<void(Item&)> function)
{
	for (auto& item : items)
		function(*item);
}

Trap* Level::trapAt(const sf::Vector2i& pos) const
{
	for (const auto& trap : traps)
	{
		if (trap->getPosition() == pos)
			return trap.get();
	}

	return nullptr;
}

sf::Vector2i Level::findPassableTile()
{
	while (true)
	{
		int x = rng.getInt(width);
		int y = rng.getInt(height);

		if (at(x, y).passable)
			return sf::Vector2i(x, y);
	}
}

sf::Vector2i Level::findRandomDoor(const sf::Vector2i& pos)
{
	std::vector<sf::Vector2i> doors;

	for (const auto& room : rooms)
	{
		sf::IntRect rect(room.left - 1, room.top - 1, room.width + 2, room.height + 2);

		if (rect.contains(pos))
		{
			for (int y = rect.top; y < rect.top + rect.height; ++y)
				for (int x = rect.left; x < rect.left + rect.width; ++x)
				{
					if (at(x, y).type == Tile::Door)
						doors.emplace_back(x, y);
				}

			break;
		}
	}

	if (doors.empty())
		return sf::Vector2i(-1, -1);

	return doors[rng.getInt(doors.size())];
}

sf::IntRect Level::roomAt(const sf::Vector2i& pos) const
{
	for (const auto& room : rooms)
		if (room.contains(pos))
			return room;
	return {};
}

bool Level::isInRoom(const sf::Vector2i& pos) const
{
	return roomAt(pos).width > 0;
}

void Level::applyTemporaryVisibility()
{
	for (const auto& cell : litCorridor)
		at(cell).visible = true;
}

void Level::illuminateRoom(const sf::IntRect& room)
{
	litCorridor.clear();
	for (int y = room.top - 1; y <= room.top + room.height; ++y)
		for (int x = room.left - 1; x <= room.left + room.width; ++x)
		{
			if (!isInBounds(x, y) || (!room.contains(x, y) && at(x, y).type != Tile::Wall))
				continue;
			at(x, y).explored = true;
			litCorridor.emplace_back(x, y);
		}
	corridorLightTime = sf::seconds(1.2f);
	applyTemporaryVisibility();
}

bool Level::lightRoom(const sf::Vector2i& pos)
{
	for (const auto& room : rooms)
		if (room.contains(pos))
		{
			for (int y = room.top; y < room.top + room.height; ++y)
				for (int x = room.left; x < room.left + room.width; ++x)
					at(x, y).transparent = true;

			if (!getWorld().getPlayerActor().hasFlag(Actor::IsBlind))
				illuminateRoom(room);

			// NOTE: You have to reload fov because Fov class cached the old map
			getWorld().reloadFov();

			return true;
		}

	return false;
}

void Level::lightCorridor(sf::Vector2i origin, Direction direction)
{
	litCorridor.clear();
	const auto isPath = [&](sf::Vector2i cell)
	{
		return isInBounds(cell) && at(cell).passable && !isInRoom(cell);
	};
	const auto remember = [&](sf::Vector2i cell)
	{
		at(cell).explored = true;
		if (std::find(litCorridor.begin(), litCorridor.end(), cell) == litCorridor.end())
			litCorridor.push_back(cell);
	};
	const auto reveal = [&](sf::Vector2i cell)
	{
		remember(cell);
		for (const auto& step : Direction::Cardinal)
		{
			const auto wall = cell + step;
			if (isInBounds(wall) && at(wall).type == Tile::Wall)
				remember(wall);
		}
	};
	reveal(origin);
	// A diagonal aim can pick either adjoining passage, never a diagonal through a wall.
	for (const auto& step : Direction::Cardinal)
	{
		if (direction != Direction::None && step.x * direction.x + step.y * direction.y <= 0)
			continue;
		auto cell = origin + step;
		while (isPath(cell))
		{
			reveal(cell);
			if (at(cell).type == Tile::Door)
				break;
			const sf::Vector2i side(-step.y, step.x);
			const bool left = isPath(cell + side);
			const bool right = isPath(cell - side);
			if (left || right)
			{
				if (left) reveal(cell + side);
				if (right) reveal(cell - side);
				if (isPath(cell + step)) reveal(cell + step);
				break;
			}
			cell += step;
		}
	}
	corridorLightTime = sf::seconds(1.2f);
	applyTemporaryVisibility();
}

void Level::setUpStairs(const sf::Vector2i& pos)
{
	at(pos).type = Tile::UpStairs;
	upStairs = pos;
}

void Level::setDownStairs(const sf::Vector2i& pos)
{
	at(pos).type = Tile::DownStairs;
	downStairs = pos;
}

void Level::removeDeadActors()
{
	auto it = std::remove_if(actors.begin(), actors.end(), std::mem_fn(&Actor::isMarkedForRemoval));
	actors.erase(it, actors.end());
}

void Level::colorize()
{
	hallucinate = true;
}

void Level::repaint()
{
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x)
		{
			Tile& tile = at(x, y);

			switch (tile.type)
			{
			case Tile::Wall:
				tile.color = Color::LightGray;
				break;

			case Tile::Floor:
			case Tile::Corridor:
				tile.color = Color::LightGray * sf::Color(100, 100, 100);
				break;

			case Tile::Door:
				tile.color = Color::Brown;
				break;

			case Tile::UpStairs:
				tile.color = Color::Cyan;
				break;
			}
		}

	for (auto& item : items)
		item->repaint();

	for (auto& actor : actors)
		actor->repaint();
}

void Level::update(sf::Time dt)
{
	secretSightTime = std::max(sf::Time::Zero, secretSightTime - dt);
	if (!litCorridor.empty())
	{
		corridorLightTime -= dt;
		if (corridorLightTime <= sf::Time::Zero)
		{
			litCorridor.clear();
			getWorld().computeFov();
		}
	}
	for (auto& item : items)
		item->update(dt);

	for (auto& actor : actors)
		actor->update(dt);

	if (BloomEffect::hallucination)
	{
		elapsedTime += dt;

		if (elapsedTime >= secondsPerTick)
		{
			elapsedTime -= secondsPerTick;
			hallucinate = true;
		}
	}
}

void Level::draw(Console& console)
{
	if (hallucinate)
	{
		// TODO: Turn stairs to random item glyphs

		elapsedTime = sf::Time::Zero;
		hallucinate = false;

		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
			{
				if (at(x, y).visible)
					at(x, y).color = randomColors[randomInt(randomColors.size())];
			}

		for (auto& item : items)
		{
			if (at(item->getPosition()).visible)
			{
				item->setChar(Item::getRandomChar());
				item->setColor(randomColors[randomInt(randomColors.size())]);
			}
		}

		for (auto& actor : actors)
		{
			if (at(actor->getPosition()).visible)
			{
				if (actor->getType() != Actor::Hero)
				{
					if (actor->getChar() == L'X' && actor->getDisguise() != L'X') // TODO: ���� ����
						actor->setDisguise(Item::getRandomChar());
					else
						actor->setDisguise(randomInt(L'A', L'Z'));
				}

				actor->setColor(randomColors[randomInt(randomColors.size())]);
			}
		}
	}

	// Apply the palette at render time so saved floors and newly opened secrets match.
	struct Palette { sf::Color wall; sf::Color floor; };
	static const Palette palettes[] = {
		{{0x5D, 0x73, 0x88}, {0x18, 0x21, 0x2B}},
		{{0x52, 0x7D, 0x6E}, {0x14, 0x25, 0x1F}},
		{{0x8C, 0x71, 0x52}, {0x2B, 0x21, 0x18}},
		{{0x72, 0x60, 0x80}, {0x21, 0x19, 0x29}},
		{{0x92, 0x86, 0x7E}, {0x25, 0x21, 0x24}},
	};
	const int depth = getWorld().getDepth();
	if (depth > 0 && !BloomEffect::hallucination)
	{
		const auto& palette = palettes[biomeIndex(depth)];
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
			{
				const auto& tile = at(x, y);
				auto color = tile.color;
				if (tile.type == Tile::Wall)
					color = palette.wall;
				else if (tile.type == Tile::Corridor)
					color = sf::Color((palette.wall.r + palette.floor.r) / 2,
						(palette.wall.g + palette.floor.g) / 2, (palette.wall.b + palette.floor.b) / 2);
				else if (tile.type == Tile::Floor)
					color = palette.floor;
				console.setChar(x, y, tile.type, color);
			}
	}
	else
		Map::draw(console);

	for (const auto& trap : traps)
	{
		if (at(trap->getPosition()).visible)
		{
			if (trap->isActive())
				trap->draw(console);
		}
	}

	for (const auto& item : items)
	{
		if (at(item->getPosition()).visible)
			item->draw(console);
	}

	for (const auto& actor : actors)
	{
		if (at(actor->getPosition()).visible)
		{
			if (getWorld().isVisible(*actor))
			{
				actor->draw(console);
				if (actor->getType() == Actor::Enemy && !actor->isDead()
					&& actor->getDisguise() == actor->getChar()
					&& !getWorld().getPlayerActor().hasFlag(Actor::IsHallucinating) && !getWorld().isCombatTest())
					Bestiary::see(actor->getChar());
			}
		}
	}
}

void Level::debugDraw(Console & console)
{
	Map::draw(console);

	for (const auto& trap : traps)
		trap->draw(console);

	for (const auto& item : items)
		item->draw(console);

	for (const auto& actor : actors)
		actor->draw(console);
}

// TODO: Better name
void Level::postProcess(Console& console)
{
	if (secretSightTime > sf::Time::Zero)
		for (const auto& secret : secretRooms)
		{
			console.setChar(secret.entrance.x, secret.entrance.y, L'?', Color::Yellow);
			console.setColorA(secret.entrance.x, secret.entrance.y, 255);
		}
	if (!getWorld().getPlayerActor().hasFlag(Actor::IsBlind))
	{
		const float strength = 0.8f * std::clamp(corridorLightTime.asSeconds() / 0.45f, 0.f, 1.f);
		for (const auto& cell : litCorridor)
			console.brightenChar(cell.x, cell.y, strength);
	}
	for (const auto& item : items)
	{
		if (!at(item->getPosition()).visible && item->hasFlag(Item::IsDetected))
			console.setChar(item->getPosition().x, item->getPosition().y, (item->getType() == ItemType::Food ? item->getChar() : '$'), sf::Color::White);
	}

	for (const auto& actor : actors)
	{
		if (!at(actor->getPosition()).visible && getWorld().getPlayerActor().hasFlag(Actor::SeeMonster))
		{
			console.setChar(actor->getPosition().x, actor->getPosition().y, actor->getChar(), sf::Color::White);
			if (actor->getType() == Actor::Enemy && !actor->isDead())
				if (!getWorld().isCombatTest())
					Bestiary::see(actor->getChar());
		}
	}
}
