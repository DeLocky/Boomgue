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
	const bool removed = std::filesystem::remove(slotPath(slot), error);
	if (error)
		return false;
	if (removed)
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
	if (world.isCombatTest() || world.isTurnAnimating())
		return false;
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
				if (cell == position)
					row += '@';
				else if (level.isInBounds(cell))
				{
					const auto& tile = level.at(cell);
					row += tile.explored || tile.visible ? previewGlyph(tile.type) : ' ';
				}
				else
					row += ' ';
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
		if (world.playerMovement.movesUsed > 0)
		{
			out << "movement-spent " << world.playerMovement.movesUsed << ' ' << world.playerMovement.audibleCells.size() << ' ';
			for (const auto& cell : world.playerMovement.audibleCells)
				writePoint(out, cell);
			out << '\n';
		}
		if (world.pendingIdentification >= 0)
			out << "identify " << world.pendingIdentification << '\n';
		out << "upgrades " << actor.highestLevel;
		for (int rank : actor.upgradeRanks)
			out << ' ' << rank;
		out << '\n';
		out << "figures";
		for (const auto& savedLevel : world.levels)
			out << ' ' << savedLevel->generationGuide;
		out << '\n';
		out << "figure-bands";
		for (const auto& level : world.levels)
		{
			out << ' ' << level->generationBands.size();
			for (const auto& band : level->generationBands)
				out << ' ' << band.left << ' ' << band.top << ' ' << band.width << ' ' << band.height;
		}
		out << '\n';
		out << "secondary-figures";
		for (const auto& level : world.levels)
			out << ' ' << level->secondaryGuide;
		out << '\n';
		out << "figure-frames";
		for (const auto& level : world.levels)
		{
			out << ' ' << level->generationFrames.size();
			for (const auto& frame : level->generationFrames)
				out << ' ' << frame.left << ' ' << frame.top << ' ' << frame.width << ' ' << frame.height;
		}
		out << '\n';
		out << "guide-styles";
		for (const auto& level : world.levels)
			out << ' ' << level->guideStyle;
		out << '\n';
		out << "guide-turns";
		for (const auto& level : world.levels)
			out << ' ' << level->turnedGuide;
		out << '\n';
		out << "rotate-guides " << world.dungeonGenerator.rotateGuides << '\n';
		out << "legacy-layout " << world.dungeonGenerator.legacyLayout << '\n';
		out << "compact-corridors " << world.dungeonGenerator.compactCorridors << '\n';
		out << "linked-corridors " << world.dungeonGenerator.linkedCorridors << '\n';
		out << "corridor-features " << world.dungeonGenerator.corridorFeatures << '\n';
		out << "monster-intents\n";
		for (const auto& level : world.levels)
			for (const auto& actor : level->actors)
				out << actor->aiHome.x << ' ' << actor->aiHome.y << ' '
					<< actor->aiTarget.x << ' ' << actor->aiTarget.y << ' '
					<< actor->aiPhase << ' ' << actor->aiDelay << '\n';
		out << "centaur-tactics\n";
		for (const auto& level : world.levels)
			for (const auto& actor : level->actors)
				if (actor->getChar() == L'C')
					out << actor->centaurArrows << ' ' << actor->centaurMoves << '\n';
		out << "reed-snake-sleep\n";
		for (const auto& level : world.levels)
			for (const auto& actor : level->actors)
				if (actor->hasFlag(Actor::IsHarmlessSnake))
					out << actor->reedSnakeTurnsAsleep << '\n';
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
	world.dungeonGenerator.legacyLayout = true;
	world.dungeonGenerator.compactCorridors = false;
	world.dungeonGenerator.linkedCorridors = false;
	world.dungeonGenerator.corridorFeatures = false;
	world.dungeonGenerator.rotateGuides = false;
	std::string extension;
	while (in >> extension)
	{
		if (extension == "legacy-layout")
			world.dungeonGenerator.legacyLayout = read<bool>(in);
		else if (extension == "compact-corridors")
			world.dungeonGenerator.compactCorridors = read<bool>(in);
		else if (extension == "linked-corridors")
			world.dungeonGenerator.linkedCorridors = read<bool>(in);
		else if (extension == "corridor-features")
			world.dungeonGenerator.corridorFeatures = read<bool>(in);
		else if (extension == "rotate-guides")
			world.dungeonGenerator.rotateGuides = read<bool>(in);
		else if (extension == "guide-turns")
		{
			for (auto& level : world.levels)
				level->turnedGuide = readRange(in, 0, 2);
		}
		else if (extension == "monster-intents")
		{
			for (auto& level : world.levels)
				for (auto& actor : level->actors)
				{
					actor->aiHome = readPoint(in);
					actor->aiTarget = readPoint(in);
					const sf::Vector2i unset(-1, -1);
					require((actor->aiHome == unset || level->isInBounds(actor->aiHome))
						&& (actor->aiTarget == unset || level->isInBounds(actor->aiTarget)));
					actor->aiPhase = readRange(in, 0, actor->getChar() == L'K' ? 4 : 2);
					actor->aiDelay = readRange(in, 0, (actor->getChar() == L'C' || actor->getChar() == L'K') ? 2 : 1);
				}
		}
		else if (extension == "centaur-tactics")
		{
			for (auto& level : world.levels)
				for (auto& actor : level->actors)
					if (actor->getChar() == L'C')
					{
						actor->centaurArrows = readRange(in, 0, 3);
						actor->centaurMoves = static_cast<unsigned int>(readRange(in, 0, 3));
					}
		}
		else if (extension == "reed-snake-sleep" || extension == "harmless-snake-recovery")
		{
			const bool sleepExtension = extension == "reed-snake-sleep";
			for (auto& level : world.levels)
				for (auto& actor : level->actors)
					if (actor->hasFlag(Actor::IsHarmlessSnake))
					{
						const int turns = readRange(in, 0, sleepExtension ? Actor::reedSnakeSleepTurns - 1 : 11);
						if (sleepExtension)
							actor->reedSnakeTurnsAsleep = turns;
					}
		}
		else if (extension == "movement-spent")
		{
			world.playerMovement.movesUsed = readRange(in, 0, 1);
			const auto& level = *world.currentLevel;
			const int count = readRange(in, 0, level.width * level.height);
			for (int i = 0; i < count; ++i)
			{
				const auto cell = readPoint(in);
				require(level.isInBounds(cell));
				world.playerMovement.audibleCells.push_back(cell);
			}
		}
		else if (extension == "identify")
			world.pendingIdentification = readRange(in, Inventory::IdPotion, Inventory::IdRingOrStick);
		else if (extension == "upgrades")
		{
			hero.highestLevel = readRange(in, hero.getLevel(), 21);
			for (auto& rank : hero.upgradeRanks)
				rank = readRange(in, 0, 2);
			require(hero.upgradePoints() >= 0);
		}
		else if (extension == "figures")
		{
			for (auto& level : world.levels)
				level->generationGuide = readRange(in, -1, 2 * Dungeon::figureCount - 1);
		}
		else if (extension == "secondary-figures")
		{
			for (auto& level : world.levels)
				level->secondaryGuide = readRange(in, -1, 2 * Dungeon::figureCount - 1);
		}
		else if (extension == "guide-styles")
		{
			for (auto& level : world.levels)
				level->guideStyle = readRange(in, 0, 2);
		}
		else if (extension == "figure-bands" || extension == "figure-frames")
		{
			for (auto& level : world.levels)
			{
				const bool frames = extension == "figure-frames";
				const int count = readRange(in, 0, frames ? 2 : Dungeon::figureRows);
				auto& rectangles = frames ? level->generationFrames : level->generationBands;
				rectangles.clear();
				for (int i = 0; i < count; ++i)
				{
					const auto origin = readPoint(in);
					const auto size = readPoint(in);
					require(size.x > 0 && size.y > 0 && size.x <= level->width && size.y <= level->height);
					require(level->isInBounds(origin) && level->isInBounds(origin + size - sf::Vector2i(1, 1)));
					rectangles.emplace_back(origin, size);
				}
			}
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
				<< tile.passable << ' ' << tile.transparent << ' ' << (tile.explored || tile.visible) << '\n';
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
	require(size == sf::Vector2i(80, 25) || size == sf::Vector2i(120, 45) ||
		size == sf::Vector2i(112, 42) || size == sf::Vector2i(128, 48) || size == sf::Vector2i(168, 56) || size == sf::Vector2i(184, 64)
		|| size == world.console.getSize());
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
