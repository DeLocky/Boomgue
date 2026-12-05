#pragma once

#include "State.hpp"

#include <vector>

class Actor;
class Item;
enum class ItemType;

class Inventory : public State
{
public:
	enum Mode
	{
		Normal,
		Apply,
		Drop,
		Throw,
		IdPotion,
		IdScroll,
		IdWeapon,
		IdArmor,
		IdRingOrStick,
	};

public:
	Inventory(Actor& actor, Mode mode = Normal);
	static const wchar_t* itemMechanic(ItemType type, int which);

	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawAfter() override;
	bool blocksUpdatesBelow() const override { return true; }

private:
	bool isClassic() const;
	void refreshItems();
	void drawItemStats(const Item& item, int left, int top);

	bool useEquipment();
	void use();
	void drop();
	void hurl(); // throw

private:
	Actor& actor;
	Mode mode;

	std::vector<Item*> items;
	int selected = -1;

	std::vector<std::wstring> commands;
	int currentCommand = -1;
};
