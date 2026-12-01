#include "WorldSave.hpp"
#include "Console.hpp"
#include "../World/World.hpp"
#include "../World/ActorPlayer.hpp"
#include "../States/Inventory.hpp"
#include "../World/Items/Armor.hpp"
#include "../World/Items/Potion.hpp"
#include "../World/Items/Ring.hpp"
#include "../World/Items/Scroll.hpp"
#include "../World/Items/Stick.hpp"
#include "../World/Items/Weapon.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <stdexcept>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace
{
	int active = 1;
	unsigned saveRevision = 0;
	constexpr int version = 1;

	std::filesystem::path slotPath(int slot)
	{
		return WorldSave::dataPath("world" + std::to_string(slot) + ".sav");
	}

	void require(bool valid)
	{
		if (!valid)
			throw std::runtime_error("Invalid world save");
	}

	template<class T>
	T read(std::istream& in)
	{
		T value{};
		require(static_cast<bool>(in >> value));
		return value;
	}

	int readRange(std::istream& in, int min, int max)
	{
		const auto value = read<int>(in);
		require(value >= min && value <= max);
		return value;
	}

	sf::Vector2i readPoint(std::istream& in)
	{
		const int x = read<int>(in);
		return { x, read<int>(in) };
	}

	void writePoint(std::ostream& out, sf::Vector2i pos)
	{
		out << pos.x << ' ' << pos.y << ' ';
	}

	void writeEntity(std::ostream& out, const Entity& item)
	{
		out << static_cast<int>(item.getChar()) << ' ' << item.Entity::getColor().toInteger() << ' ';
		writePoint(out, item.getPosition());
	}

	void readEntity(std::istream& in, Entity& item)
	{
		item.setChar(static_cast<wchar_t>(readRange(in, 0, 65535)));
		item.setColor(sf::Color(read<sf::Uint32>(in)));
		item.setPosition(readPoint(in));
	}

	int indexOf(const Actor& actor, const Item* ptr)
	{
		for (std::size_t i = 0; i < actor.pack.size(); ++i)
			if (actor.pack[i].get() == ptr)
				return static_cast<int>(i);
		return -1;
	}

	Item* readEquipment(std::istream& in, Actor& actor)
	{
		const auto index = readRange(in, -1, static_cast<int>(actor.pack.size()) - 1);
		return index < 0 ? nullptr : actor.pack[index].get();
	}

	WorldSave::Summary readSummary(std::istream& in)
	{
		require(read<std::string>(in) == "BOOMGUE");
		require(read<int>(in) == version);
		WorldSave::Summary result;
		require(static_cast<bool>(in >> result.depth >> result.level >> result.hp >> result.maxHp >> result.strength >> result.gold));
		for (auto& row : result.preview)
		{
			require(static_cast<bool>(in >> std::quoted(row)));
			require(row.size() == WorldSave::previewWidth);
		}
		return result;
	}

	char previewGlyph(Tile::Type type)
	{
		switch (type)
		{
		case Tile::Wall: return '#';
		case Tile::Door: return '+';
		case Tile::UpStairs: return '<';
		case Tile::DownStairs: return '>';
		case Tile::Floor: return '.';
		case Tile::Corridor: return ',';
		default: return ' ';
		}
	}
}

std::filesystem::path WorldSave::dataPath(const std::string& filename)
{
	static const auto directory = []
	{
#ifdef _WIN32
		std::wstring executable(32768, L'\0');
		const auto length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
		if (length > 0 && length < executable.size())
		{
			executable.resize(length);
			return std::filesystem::path(executable).parent_path();
		}
#endif
		return std::filesystem::path(".");
	}();
	return directory / filename;
}

std::optional<WorldSave::Summary> WorldSave::inspect(int slot)
{
	if (slot < 1 || slot > slotCount)
		return std::nullopt;
	try
	{
		std::ifstream in(slotPath(slot));
		return readSummary(in);
	}
	catch (...)
	{
		return std::nullopt;
	}
}

bool WorldSave::exists(int slot)
{
	std::error_code error;
	return std::filesystem::exists(slotPath(slot), error);
}

bool WorldSave::erase(int slot)
{
	if (slot < 1 || slot > slotCount)
		return false;

	std::error_code error;
	if (!std::filesystem::remove(slotPath(slot), error) || error)
		return false;

	++saveRevision;
	return true;
}

unsigned WorldSave::revision()
{
	return saveRevision;
}

int WorldSave::mostRecent()
{
	int result = 0;
	auto latest = std::filesystem::file_time_type::min();
	for (int slot = 1; slot <= slotCount; ++slot)
	{
		const auto info = inspect(slot);
		if (!info || !info->alive())
			continue;
		std::error_code error;
		const auto time = std::filesystem::last_write_time(slotPath(slot), error);
		if (!error && (result == 0 || time > latest))
		{
			result = slot;
			latest = time;
		}
	}
	return result;
}

int WorldSave::activeSlot() { return active; }
void WorldSave::setActiveSlot(int slot) { active = slot; }

bool WorldSave::write(int slot, const World& world)
{
	try
	{
		const auto path = slotPath(slot);
		auto temporary = path;
		temporary += ".tmp";
		std::ofstream out(temporary, std::ios::trunc);
		out.exceptions(std::ios::failbit | std::ios::badbit);
		const auto& actor = *world.playerActor;
		const auto& level = *world.currentLevel;
		const auto position = actor.getPosition();

		out << "BOOMGUE " << version << '\n' << world.currentDepth << ' ' << actor.getLevel()
			<< ' ' << actor.getHp() << ' ' << actor.getMaxHp() << ' ' << actor.getStr() << ' ' << actor.purse << '\n';
		for (int y = -previewHeight / 2; y <= previewHeight / 2; ++y)
		{
			std::string row;
			for (int x = -previewWidth / 2; x <= previewWidth / 2; ++x)
			{
				const auto cell = position + sf::Vector2i(x, y);
				row += cell == position ? '@' : level.isInBounds(cell) && level.at(cell).explored
					? previewGlyph(level.at(cell).type) : ' ';
			}
			out << std::quoted(row) << '\n';
		}

		out << world.rng.seed << ' ' << world.rng.mt << '\n'
			<< world.currentDepth << ' ' << world.fovRange << ' ' << world.wanderTime << ' '
			<< world.commandTime.asMicroseconds() << ' ' << world.dungeonGenerator.noFood << ' '
			<< Actor::getGripHits() << ' ' << Item::Group << '\n'
			<< Potion::knowledge() << ' ' << Scroll::knowledge() << ' '
			<< Ring::knowledge() << ' ' << Stick::knowledge() << '\n'
			<< world.levels.size() << '\n';
		for (const auto& savedLevel : world.levels)
			writeLevel(out, *savedLevel);
		if (world.pendingIdentification >= 0)
			out << "identify " << world.pendingIdentification << '\n';
		out << "upgrades " << actor.highestLevel;
		for (int rank : actor.upgradeRanks)
			out << ' ' << rank;
		out << '\n';
		out.close();

#ifdef _WIN32
		return MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
		std::filesystem::rename(temporary, path);
		return true;
#endif
	}
	catch (...)
	{
		return false;
	}
}

void WorldSave::load(int slot, World& world)
{
	std::ifstream in(slotPath(slot));
	const auto info = readSummary(in);
	require(info.alive());
	const auto seed = read<unsigned int>(in);
	const auto engine = read<std::mt19937>(in);
	world.currentDepth = readRange(in, 1, 2048);
	world.fovRange = read<float>(in);
	world.wanderTime = read<int>(in);
	world.commandTime = sf::microseconds(read<sf::Int64>(in));
	world.dungeonGenerator.noFood = read<int>(in);
	const auto gripHits = read<int>(in);
	const auto nextGroup = readRange(in, 4, 100000000);
	const auto potionKnowledge = read<unsigned long long>(in);
	const auto scrollKnowledge = read<unsigned long long>(in);
	const auto ringKnowledge = read<unsigned long long>(in);
	const auto stickKnowledge = read<unsigned long long>(in);

	const auto levelCount = readRange(in, static_cast<int>(world.currentDepth), 2048);
	for (int i = 0; i < levelCount; ++i)
		world.levels.push_back(readLevel(in, world));
	world.currentLevel = world.levels[world.currentDepth - 1].get();
	require(world.playerActor && !world.playerActor->isDead()
		&& std::any_of(world.currentLevel->actors.begin(), world.currentLevel->actors.end(),
			[&world](const auto& actor) { return actor.get() == world.playerActor; }));

	auto& hero = *world.playerActor;
	hero.recordLevel(hero.getLevel());
	std::string extension;
	while (in >> extension)
	{
		if (extension == "identify")
			world.pendingIdentification = readRange(in, Inventory::IdPotion, Inventory::IdRingOrStick);
		else if (extension == "upgrades")
		{
			hero.highestLevel = readRange(in, hero.getLevel(), 21);
			for (auto& rank : hero.upgradeRanks)
				rank = readRange(in, 0, 2);
			require(hero.upgradePoints() >= 0);
		}
		else
			require(false);
	}

	world.rng.seed = seed;
	world.rng.mt.seed(seed);
	Item::initItems(world.rng);
	world.rng.mt = engine;
	Potion::restoreKnowledge(potionKnowledge);
	Scroll::restoreKnowledge(scrollKnowledge);
	Ring::restoreKnowledge(ringKnowledge);
	Stick::restoreKnowledge(stickKnowledge);
	Item::Group = nextGroup;
	Actor::setGripHits(gripHits);
	world.playerActor->running = false;
}

void WorldSave::writeItem(std::ostream& out, const Item& item)
{
	out << static_cast<int>(item.type) << ' ' << item.which << ' ' << item.count << ' '
		<< item.flags << ' ' << item.group << ' ';
	writeEntity(out, item);
	switch (item.type)
	{
	case ItemType::Armor: out << static_cast<const Armor&>(item).armor << ' '; break;
	case ItemType::Weapon: out << item.getHitPlus() << ' ' << item.getDamagePlus() << ' '; break;
	case ItemType::Ring: out << item.getRingPower() << ' '; break;
	case ItemType::Stick: out << static_cast<const Stick&>(item).charges << ' '; break;
	default: break;
	}
	out << '\n';
}

std::unique_ptr<Item> WorldSave::readItem(std::istream& in)
{
	const auto type = static_cast<ItemType>(readRange(in, 0, static_cast<int>(ItemType::TypeCount) - 1));
	const auto which = read<int>(in);
	std::unique_ptr<Item> item;
	switch (type)
	{
	case ItemType::Armor:
		require(which >= 0 && which < Armor::MaxArmors);
		item = std::make_unique<Armor>(type);
		break;
	case ItemType::Weapon:
		require(which >= 0 && which < Weapon::MaxWeapons);
		item = std::make_unique<Weapon>(type);
		break;
	case ItemType::Ring:
		require(which >= 0 && which < Ring::MaxRings);
		item = std::make_unique<Ring>(type);
		break;
	case ItemType::Stick:
		require(which >= 0 && which < Stick::MaxSticks);
		item = std::make_unique<Stick>(type);
		break;
	case ItemType::Potion:
		require(which >= 0 && which < Potion::MaxPotions);
		item = std::make_unique<Potion>(type);
		break;
	case ItemType::Scroll:
		require(which >= 0 && which < Scroll::MaxScrolls);
		item = std::make_unique<Scroll>(type);
		break;
	default:
		item = std::make_unique<Item>(type);
		break;
	}
	item->which = which;
	item->count = readRange(in, 1, 100000000);
	item->flags = read<int>(in);
	item->group = read<int>(in);
	readEntity(in, *item);
	switch (type)
	{
	case ItemType::Armor: static_cast<Armor&>(*item).armor = read<int>(in); break;
	case ItemType::Weapon:
		static_cast<Weapon&>(*item).hitPlus = read<int>(in);
		static_cast<Weapon&>(*item).damagePlus = read<int>(in);
		break;
	case ItemType::Ring: static_cast<Ring&>(*item).power = read<int>(in); break;
	case ItemType::Stick: static_cast<Stick&>(*item).charges = read<int>(in); break;
	default: break;
	}
	return item;
}

void WorldSave::writeActor(std::ostream& out, const Actor& actor)
{
	out << static_cast<int>(actor.type) << ' ';
	writeEntity(out, actor);
	out << static_cast<int>(actor.disguise) << ' ' << actor.flags << ' ';
	const auto& stats = actor.stats;
	out << stats.exp << ' ' << stats.level << ' ' << stats.armor << ' ' << std::quoted(stats.damage)
		<< ' ' << stats.hp << ' ' << stats.maxhp << ' ' << stats.str << ' ' << stats.maxstr << ' ';
	writePoint(out, actor.destination);
	writePoint(out, actor.lastDir);
	out << actor.turnsWaited << ' ' << actor.purse << ' ' << actor.ntimes << ' ' << actor.turn << '\n';
	if (actor.type == Actor::Hero)
	{
		const auto& hero = static_cast<const ActorPlayer&>(actor);
		out << hero.amulet << ' ' << hero.quiet << ' ' << hero.foodLeft << '\n';
	}
	out << actor.effects.size() << '\n';
	for (const auto& effect : actor.effects)
		out << effect->getFlag() << ' ' << effect->getDuration() << '\n';
	out << actor.pack.size() << '\n';
	for (const auto& item : actor.pack)
		writeItem(out, *item);
	for (const auto* item : actor.equipment)
		out << indexOf(actor, item) << ' ';
	out << indexOf(actor, actor.thrownItem) << ' ' << indexOf(actor, actor.thrownBomb) << '\n';
}

std::unique_ptr<Actor> WorldSave::readActor(std::istream& in, World& world)
{
	const auto type = static_cast<Actor::Type>(readRange(in, Actor::Hero, Actor::Neutral));
	std::unique_ptr<Actor> actor;
	if (type == Actor::Hero)
	{
		require(!world.playerActor);
		auto hero = std::make_unique<ActorPlayer>(L'@');
		world.playerActor = hero.get();
		actor = std::move(hero);
	}
	else
		actor = std::make_unique<Actor>(L'A');
	actor->type = type;
	readEntity(in, *actor);
	require(type == Actor::Hero ? actor->getChar() == L'@' :
		actor->getChar() >= L'A' && actor->getChar() <= L'Z');
	actor->disguise = static_cast<wchar_t>(readRange(in, 0, 65535));
	actor->flags = read<int>(in);
	auto& stats = actor->stats;
	require(static_cast<bool>(in >> stats.exp >> stats.level >> stats.armor >> std::quoted(stats.damage)
		>> stats.hp >> stats.maxhp >> stats.str >> stats.maxstr));
	actor->destination = readPoint(in);
	const auto direction = readPoint(in);
	actor->lastDir = Direction(direction.x, direction.y);
	require(static_cast<bool>(in >> actor->turnsWaited >> actor->purse >> actor->ntimes >> actor->turn));
	if (type == Actor::Hero)
	{
		auto& hero = static_cast<ActorPlayer&>(*actor);
		require(static_cast<bool>(in >> hero.amulet >> hero.quiet >> hero.foodLeft));
	}
	const auto effects = readRange(in, 0, 100);
	for (int i = 0; i < effects; ++i)
	{
		const auto flag = read<int>(in);
		const auto duration = read<int>(in);
		actor->effects.push_back(std::make_unique<Effect>(flag, duration));
	}
	const auto inventory = readRange(in, 0, 1000);
	for (int i = 0; i < inventory; ++i)
		actor->pack.push_back(readItem(in));
	for (auto& item : actor->equipment)
		item = readEquipment(in, *actor);
	actor->thrownItem = readEquipment(in, *actor);
	actor->thrownBomb = readEquipment(in, *actor);
	return actor;
}

void WorldSave::writeLevel(std::ostream& out, const Level& level)
{
	out << level.width << ' ' << level.height << ' ';
	writePoint(out, level.upStairs);
	writePoint(out, level.downStairs);
	out << '\n';
	for (int y = 0; y < level.height; ++y)
		for (int x = 0; x < level.width; ++x)
		{
			const auto& tile = level.at(x, y);
			out << static_cast<int>(tile.type) << ' ' << tile.color.toInteger() << ' '
				<< tile.passable << ' ' << tile.transparent << ' ' << tile.explored << '\n';
		}

	out << level.rooms.size() << '\n';
	for (const auto& room : level.rooms)
		out << room.left << ' ' << room.top << ' ' << room.width << ' ' << room.height << '\n';
	out << level.secretRooms.size() << '\n';
	for (const auto& room : level.secretRooms)
	{
		writePoint(out, room.entrance);
		writePoint(out, room.direction);
		out << '\n';
	}
	out << level.traps.size() << '\n';
	for (const auto& trap : level.traps)
	{
		out << static_cast<int>(trap->type) << ' ' << trap->active << ' ';
		writeEntity(out, *trap);
		out << '\n';
	}
	out << level.items.size() << '\n';
	for (const auto& item : level.items)
		writeItem(out, *item);
	out << level.actors.size() << '\n';
	for (const auto& actor : level.actors)
		writeActor(out, *actor);
}

std::unique_ptr<Level> WorldSave::readLevel(std::istream& in, World& world)
{
	const auto size = readPoint(in);
	require(size == world.console.getSize());
	auto level = std::make_unique<Level>(world.rng, size.x, size.y);
	level->upStairs = readPoint(in);
	level->downStairs = readPoint(in);
	require(level->isInBounds(level->upStairs) && level->isInBounds(level->downStairs));

	for (int y = 0; y < level->height; ++y)
		for (int x = 0; x < level->width; ++x)
		{
			auto& tile = level->at(x, y);
			tile.type = static_cast<Tile::Type>(readRange(in, 0, 65535));
			tile.color = sf::Color(read<sf::Uint32>(in));
			require(static_cast<bool>(in >> tile.passable >> tile.transparent >> tile.explored));
		}

	const auto roomCount = readRange(in, 0, 100);
	for (int i = 0; i < roomCount; ++i)
	{
		const auto position = readPoint(in);
		const auto extent = readPoint(in);
		require(extent.x > 0 && extent.y > 0 && extent.x <= size.x && extent.y <= size.y
			&& level->isInBounds(position) && level->isInBounds(position + extent - sf::Vector2i(1, 1)));
		level->rooms.emplace_back(position, extent);
	}
	const auto secrets = readRange(in, 0, 20);
	for (int i = 0; i < secrets; ++i)
	{
		const auto entrance = readPoint(in);
		const auto direction = readPoint(in);
		require(std::find(Direction::Cardinal.begin(), Direction::Cardinal.end(), direction) != Direction::Cardinal.end()
			&& level->placeSecretRoom(entrance, direction));
	}
	const auto traps = readRange(in, 0, 100);
	for (int i = 0; i < traps; ++i)
	{
		auto trap = std::make_unique<Trap>(static_cast<Trap::Type>(readRange(in, 0, Trap::TrapCount - 1)));
		trap->active = read<bool>(in);
		readEntity(in, *trap);
		require(level->isInBounds(trap->getPosition()));
		level->traps.push_back(std::move(trap));
	}
	const auto objects = readRange(in, 0, 2000);
	for (int i = 0; i < objects; ++i)
	{
		auto item = readItem(in);
		require(level->isInBounds(item->getPosition()));
		level->items.push_back(std::move(item));
	}
	const auto actors = readRange(in, 0, 2000);
	for (int i = 0; i < actors; ++i)
	{
		auto actor = readActor(in, world);
		require(level->isInBounds(actor->getPosition()));
		level->actors.push_back(std::move(actor));
	}
	return level;
}
