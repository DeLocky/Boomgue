#include "Inventory.hpp"
#include "../Utility/Language.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/Controls.hpp"
#include "../World/World.hpp"
#include "../Action/ItemAction.hpp"
#include "../Graphics/Color.hpp"

#include "../World/Items/Armor.hpp"
#include "../World/Items/Ring.hpp"
#include "../World/Items/Stick.hpp"
#include "../World/Items/Weapon.hpp"

#include <algorithm>
#include <cwctype> // iswalpha, towupper

namespace
{
	const std::wstring hotkeys = L"abcdefghijklmnopqrstuvwxyz";
}

Inventory::Inventory(Actor& actor, Mode mode)
	: actor(actor)
	, mode(mode)
{
	switch (mode)
	{
	case Normal:
	case Apply:
	case Drop:
		for (const auto& item : actor.pack)
			items.emplace_back(item.get());
		break;

	case Throw:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Weapon || item->isBomb())
				items.emplace_back(item.get());
		break;

	case IdPotion:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Potion && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdScroll:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Scroll && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdWeapon:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Weapon && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdArmor:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Armor && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdRingOrStick:
		for (const auto& item : actor.pack)
			if ((item->getType() == ItemType::Ring || item->getType() == ItemType::Stick) && !item->isIdentified())
				items.emplace_back(item.get());
		break;
	}
}

void Inventory::handleKeyboard(sf::Keyboard::Key key)
{
	if (Controls::canonical(key) == sf::Keyboard::E && mode == Normal)
	{
		stack->popState();
		return;
	}

	if (currentCommand >= 0)
	{
		switch (key)
		{
		case sf::Keyboard::Escape:
		case sf::Keyboard::Insert:
		case sf::Keyboard::Numpad0:
			currentCommand = -1; // Close popup
			break;

		case sf::Keyboard::Up:
		case sf::Keyboard::Left:
		case sf::Keyboard::Numpad8:
		case sf::Keyboard::Numpad4:
			currentCommand = (currentCommand + commands.size() - 1) % commands.size();
			playSound(SoundID::Bell);
			break;

		case sf::Keyboard::Down:
		case sf::Keyboard::Right:
		case sf::Keyboard::Numpad2:
		case sf::Keyboard::Numpad6:
			currentCommand = (currentCommand + 1) % commands.size();
			playSound(SoundID::Bell);
			break;

		case sf::Keyboard::Space:
		case sf::Keyboard::Return:
			stack->popState();

			if (currentCommand == 1) // Drop
				drop();
			else if (currentCommand == 2) // Throw
				hurl();
			else // currentCommand == 0 // Apply
				use();

			playSound(SoundID::Bell);
			break;
		}

		return;
	}

	switch (key)
	{
	case sf::Keyboard::Escape:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
		if (mode >= IdPotion && !items.empty())
			message(L"you must identify something.", Color::White);
		else
		{
			if (mode >= IdPotion)
			{
				getWorld().setPendingIdentification(-1);
				getWorld().endPlayerTurn();
			}
			stack->popState();
		}
		break;

	case sf::Keyboard::Up:
	case sf::Keyboard::Left:
	case sf::Keyboard::Numpad8:
	case sf::Keyboard::Numpad4:
		if (selected >= 0)
		{
			selected = (selected + items.size() - 1) % items.size();

			if (items.size() > 1)
				playSound(SoundID::Bell);
		}
		break;

	case sf::Keyboard::Down:
	case sf::Keyboard::Right:
	case sf::Keyboard::Numpad2:
	case sf::Keyboard::Numpad6:
		if (selected >= 0)
		{
			selected = (selected + 1) % items.size();

			if (items.size() > 1)
				playSound(SoundID::Bell);
		}
		break;

	case sf::Keyboard::Space:
	case sf::Keyboard::Return:
		if (selected >= 0 && !actor.isDead())
		{
			if (mode == Normal)
			{
				commands.clear();
				currentCommand = 0;

				Item& item = *items[selected];
				std::wstring command;

				switch (item.getType())
				{
				case ItemType::Potion:
					command = translate(L"Drink", L"\u0412\u044b\u043f\u0438\u0442\u044c");
					break;

				case ItemType::Scroll:
					command = translate(L"Read", L"\u0427\u0438\u0442\u0430\u0442\u044c");
					break;

				case ItemType::Food:
					command = translate(L"Eat", L"\u0421\u044a\u0435\u0441\u0442\u044c");
					break;

				case ItemType::Weapon:
				case ItemType::Armor:
				case ItemType::Ring:
					command = translate(L"Equip", L"\u041d\u0430\u0434\u0435\u0442\u044c");

					for (int j = 0; j < Actor::MaxSlot; ++j)
					{
						if (actor.getEquipment(static_cast<Actor::Slot>(j)) == &item)
						{
							command = translate(L"Remove", L"\u0421\u043d\u044f\u0442\u044c");
							break;
						}
					}
					break;

				case ItemType::Bomb:
				case ItemType::SmallBomb:
					command = translate(L"Throw", L"\u041c\u0435\u0442\u043d\u0443\u0442\u044c");
					break;

				case ItemType::Stick:
					command = translate(L"Zap", L"\u041d\u0430\u043f\u0440\u0430\u0432\u0438\u0442\u044c");
					break;

				default:
					command = translate(L"Use", L"\u041f\u0440\u0438\u043c\u0435\u043d\u0438\u0442\u044c");
					break;
				}

				commands.emplace_back(command);
				commands.emplace_back(translate(L"Drop", L"\u0411\u0440\u043e\u0441\u0438\u0442\u044c"));
				if (!item.isBomb())
					commands.emplace_back(translate(L"Throw", L"\u041c\u0435\u0442\u043d\u0443\u0442\u044c"));

				playSound(SoundID::StatsOpen);
			}

			else
			{
				stack->popState();

				if (mode == Drop)
					drop();
				else if (mode == Throw)
					hurl();
				else
					use();

				playSound(SoundID::Bell);
			}
		}
		break;
	}

	if (!isClassic())
		return;

	if (selected >= 0 && !actor.isDead() && key >= sf::Keyboard::A && key <= sf::Keyboard::Z)
	{
		wchar_t ch = L'a' + (key - sf::Keyboard::A);

		for (std::size_t i = 0; i < hotkeys.size(); ++i)
		{
			if (hotkeys[i] == ch && i < items.size())
			{
				stack->popState();
				selected = i;

				if (mode == Drop)
					drop();
				else if (mode == Throw)
					hurl();
				else
					use();
				
				playSound(SoundID::Bell);
				break;
			}
		}
	}
}

void Inventory::update(sf::Time dt)
{
}

void Inventory::drawAfter()
{
	int width = 40; // console->getSize().x / 2;
	int height = items.size() + 2;
	int left = 21;
	int top = items.size() >= 23 ? 0 : 1;

	if (height <= 2)
		height = 3;
	else if (selected < 0)
		selected = 0;

	drawRect(left, top, width, height);

	std::wstring header;

	if (mode == Apply)
		header += translate(L" Use what? ", L" \u0427\u0442\u043e \u043f\u0440\u0438\u043c\u0435\u043d\u0438\u0442\u044c? ");
	else if (mode == Drop)
		header += translate(L" Drop what? ", L" \u0427\u0442\u043e \u0431\u0440\u043e\u0441\u0438\u0442\u044c? ");
	else if (mode == Throw)
		header += translate(L" Throw what? ", L" \u0427\u0442\u043e \u043c\u0435\u0442\u043d\u0443\u0442\u044c? ");
	else
		header += translate(L" Inventory ", L" \u0418\u043d\u0432\u0435\u043d\u0442\u0430\u0440\u044c ");
	
	std::size_t goldSign = header.size();

	header += L"$ " + std::to_wstring(actor.purse) + L" ";

	std::wstring footer = L" (" + std::to_wstring(actor.getNumItems()) + L"/" + std::to_wstring(Actor::MaxPackSize) + L") ";

	console->setString(left + (width - header.size()) / 2, top, header);
	console->setString(left + (width - footer.size()) / 2, top + height - 1, footer, Color::DarkGray);
	console->setColor(left + (width - header.size()) / 2 + goldSign, top, Color::Yellow, Console::TextLayer);

	for (std::size_t i = 0; i < items.size(); ++i)
	{
		Item& item = *items[i];
		std::wstring name;

		// "a) "
		if (isClassic())
		{
			if (i < Actor::MaxPackSize)
				name += hotkeys[i];
			else
				name += L'?';

			name += L") ";
		}

		// "> "
		else
		{
			if (i == selected)
				name += L"> ";
			else
				name += L"  ";
		}

		std::size_t charSign = name.size();

		name += item.getChar();
		name += L' ';

		std::size_t nameBegin = name.size();

		name += item.getAName();

		if (std::iswalpha(name[nameBegin]))
			name[nameBegin] = std::towupper(name[nameBegin]);

		if (static_cast<int>(name.size()) > width - 4)
		{
			name.resize(width - 7);
			name += L"...";
		}

		// TODO: 장착하고 있는 저주 아이템은 식별되지 않은 경우에도 붉은 색으로 표시

		int x = left + 2;
		int y = top + 1 + i;

		if (item.isIdentified())
		{
			if (item.hasFlag(Item::IsCursed))
				console->setString(x, y, name, Color::Red);
			else
				console->setString(x, y, name);
		}

		else
			console->setString(x, y, name, Color::White);

		console->setColor(x, y, 2, 1, sf::Color::White, Console::TextLayer);
		console->setColor(x + charSign, y, item.getColor(), Console::TextLayer);

		for (int j = 0; j < Actor::MaxSlot; ++j)
		{
			if (actor.getEquipment(static_cast<Actor::Slot>(j)) == &item)
			{
				std::wstring str = (j == Actor::Weapon ? translate(L"(in hand)", L"(\u0432 \u0440\u0443\u043a\u0430\u0445)") : translate(L"(worn)", L"(\u043d\u0430\u0434\u0435\u0442\u043e)"));
				console->setString(x + name.size() + 1, y, str, Color::DarkGray);
				break;
			}
		}

		if (i == selected)
			console->setColor(x + nameBegin, y, name.size() - nameBegin, 1, Color::DarkViolet);
	}

	if (items.empty())
	{
		std::wstring str = (mode == Normal ? translate(L"Your pack is empty", L"\u0420\u044e\u043a\u0437\u0430\u043a \u043f\u0443\u0441\u0442") : translate(L"You don't have anything appropriate", L"\u041d\u0435\u0442 \u043f\u043e\u0434\u0445\u043e\u0434\u044f\u0449\u0438\u0445 \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u043e\u0432"));
		console->setString(left + (width - str.size()) / 2, top + 1, str, Color::DarkGray);
	}

	if (currentCommand >= 0)
	{
		int x = left + width;
		int y = 1;

		drawRect(x, y, 16, 5);

		for (std::size_t i = 0; i < commands.size(); ++i)
		{
			if (i == currentCommand)
				console->setString(x + 2, y + 1 + i, L"> " + commands[i]);
			else
				console->setString(x + 2, y + 1 + i, L"  " + commands[i]);
		}

		console->setColor(x + 4, y + 1 + currentCommand, commands[currentCommand].size(), 1, Color::DarkViolet);
		drawItemStats(*items[selected], x, y + 6);
	}
}

void Inventory::drawItemStats(const Item& item, int left, int top)
{
	const int width = console->getSize().x - left;
	std::vector<std::wstring> lines;
	const auto add = [&lines](const wchar_t* label, const std::wstring& value)
	{
		lines.emplace_back(std::wstring(label) + L" " + value);
	};
	const auto signedValue = [](int value)
	{
		return (value >= 0 ? L"+" : L"") + std::to_wstring(value);
	};
	const auto dice = [](const std::string& damage)
	{
		std::wstring result(damage.begin(), damage.end());
		std::replace(result.begin(), result.end(), L'x', L'd');
		return result;
	};

	if (item.getCount() > 1)
		add(translate(L"Count", L"\u041a\u043e\u043b-\u0432\u043e"), std::to_wstring(item.getCount()));

	if (!item.isIdentified())
		lines.emplace_back(translate(L"Unidentified", L"\u041d\u0435 \u043e\u043f\u043e\u0437\u043d\u0430\u043d\u043e"));
	else
	{
		switch (item.getType())
		{
		case ItemType::Weapon:
			add(translate(L"To hit", L"\u041a \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u044e"), signedValue(item.getHitPlus()));
			add(translate(L"Bonus damage", L"\u041a \u0443\u0440\u043e\u043d\u0443"), signedValue(item.getDamagePlus()));
			add(translate(L"Base damage", L"\u0411\u0430\u0437\u043e\u0432\u044b\u0439 \u0443\u0440\u043e\u043d"), dice(item.getDamage()));
			if (item.getLaunch() == Weapon::Bow)
				add(translate(L"From bow", L"\u0418\u0437 \u043b\u0443\u043a\u0430"), dice(item.getDamageThrown()));
			else if (item.getDamage() != item.getDamageThrown())
				add(translate(L"Thrown", L"\u041f\u0440\u0438 \u0431\u0440\u043e\u0441\u043a\u0435"), dice(item.getDamageThrown()));
			break;

		case ItemType::Armor:
		{
			const auto& armor = static_cast<const Armor&>(item);
			add(translate(L"Armor bonus", L"\u041a \u0437\u0430\u0449\u0438\u0442\u0435"), signedValue(armor.getEnchantment()));
			add(translate(L"Protection", L"\u0417\u0430\u0449\u0438\u0442\u0430"), std::to_wstring(10 - armor.getArmor()));
			break;
		}

		case ItemType::Ring:
		{
			const wchar_t* label = nullptr;
			switch (item.getWhich())
			{
			case Ring::Protect: label = translate(L"To armor", L"\u041a \u0437\u0430\u0449\u0438\u0442\u0435"); break;
			case Ring::AddStrength: label = translate(L"To strength", L"\u041a \u0441\u0438\u043b\u0435"); break;
			case Ring::AddHit: label = translate(L"To hit", L"\u041a \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u044e"); break;
			case Ring::AddDamage: label = translate(L"Bonus damage", L"\u041a \u0443\u0440\u043e\u043d\u0443"); break;
			}
			if (label)
				add(label, signedValue(item.getRingPower()));
			break;
		}

		case ItemType::Bomb:
		case ItemType::SmallBomb:
			add(translate(L"Center", L"\u0426\u0435\u043d\u0442\u0440"), item.isSmallBomb() ? L"2d4" : L"3d4");
			add(translate(L"Nearby", L"\u0412\u043e\u043a\u0440\u0443\u0433"), item.isSmallBomb() ? L"1" : L"1d4");
			break;

		case ItemType::Stick:
			add(translate(L"Charges", L"\u0417\u0430\u0440\u044f\u0434\u044b"),
				std::to_wstring(static_cast<const Stick&>(item).getCharges()));
			break;

		default:
			break;
		}
	}

	if (lines.empty())
		add(translate(L"Count", L"\u041a\u043e\u043b-\u0432\u043e"), std::to_wstring(item.getCount()));

	drawRect(left, top, width, static_cast<int>(lines.size()) + 2);
	const std::wstring title = translate(L" Stats ", L" \u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b ");
	console->setString(left + (width - static_cast<int>(title.size())) / 2, top, title, Color::Yellow);
	for (const auto& line : lines)
		console->setString(left + 2, ++top, line.substr(0, width - 3));
}

bool Inventory::isClassic() const
{
	return mode == Apply || mode == Drop || mode == Throw;
}

void Inventory::use()
{
	Item& item = *items[selected];

	if (mode == Drop)
	{
		drop();
		return;
	}

	else if (mode == Throw || item.isBomb())
	{
		hurl();
		return;
	}

	else if (mode >= IdPotion)
	{
		item.identify();
		getWorld().setPendingIdentification(-1);
		message(L"this is {0}.", { item });
		getWorld().endPlayerTurn();
	}

	else // Use
	{
		if (item.getType() == ItemType::Stick)
		{
			std::make_unique<UseAction>(item)->perform(actor);
			return; // Do no remove this code, Inventory will be destructed after 'perform'
		}

		if (std::make_unique<UseAction>(item)->perform(actor))
			getWorld().endPlayerTurn();
	}
}

void Inventory::drop()
{
	Item& item = *items[selected];

	if (item.dropCheck(actor))
		std::make_unique<DropAction>(item)->perform(actor);

	getWorld().endPlayerTurn();
}

void Inventory::hurl()
{
	Item& item = *items[selected];

	std::make_unique<ThrowAction>(item)->perform(actor);
}
