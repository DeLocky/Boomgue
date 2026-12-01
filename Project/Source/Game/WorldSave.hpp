#pragma once

#include <filesystem>
#include <optional>
#include <array>
#include <string>
#include <iosfwd>
#include <memory>

class Actor;
class Item;
class Level;
class World;

class WorldSave
{
public:
	static constexpr int slotCount = 3;
	static constexpr int previewWidth = 15;
	static constexpr int previewHeight = 7;

	struct Summary
	{
		int depth = 1, level = 1, hp = 0, maxHp = 0, strength = 0, gold = 0;
		std::array<std::string, previewHeight> preview;
		bool alive() const { return hp > 0; }
	};

	static std::filesystem::path dataPath(const std::string& filename);
	static std::optional<Summary> inspect(int slot);
	static bool exists(int slot);
	static bool erase(int slot);
	static unsigned revision();
	static int mostRecent();
	static int activeSlot();
	static void setActiveSlot(int slot);
	static bool write(int slot, const World& world);
	static void load(int slot, World& world);

private:
	static void writeItem(std::ostream& out, const Item& item);
	static std::unique_ptr<Item> readItem(std::istream& in);
	static void writeActor(std::ostream& out, const Actor& actor);
	static std::unique_ptr<Actor> readActor(std::istream& in, World& world);
	static void writeLevel(std::ostream& out, const Level& level);
	static std::unique_ptr<Level> readLevel(std::istream& in, World& world);
};
