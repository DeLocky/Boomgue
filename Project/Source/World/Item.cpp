#include "Item.hpp"
#include "../Utility/Language.hpp"
#include "ActorPlayer.hpp" // REMOVE:
#include "../Graphics/Color.hpp"
#include "../Utility/Rng.hpp"
#include "../Utility/Utility.hpp"

// Items
#include "Items/Potion.hpp"
#include "Items/Scroll.hpp"
#include "Items/Weapon.hpp"
#include "Items/Armor.hpp"
#include "Items/Ring.hpp"
#include "Items/Stick.hpp"

#include <sstream>
#include <cassert>

namespace
{
	/* extern.c */
	std::vector<Item::Info> things =
	{
		{ L"potion", 23, L'!' },
		{ L"sroll",  29, L'?' },
		{ L"food",   16, L'%' },
		{ L"weapon",  7, L')' },
		{ L"armor",   7, L'[' },
		{ L"ring",    4, L'=' },
		{ L"stick",   4, L'/' },
		{ L"gold",    0, L'*' },
		{ L"amulet",  0, L'"' },
		{ L"bomb",    2, L'&' },
		{ L"small bomb", 8, L'o' },
	};

	constexpr int goldGroup = 1;
	constexpr int bombGroup = 2;
	constexpr int smallBombGroup = 3;
	const std::wstring fruit = L"slime-mold";
}

int Item::Group = smallBombGroup + 1;

wchar_t Item::glyph(ItemType type)
{
	return things[static_cast<int>(type)].worth;
}

Item::Item(ItemType type)
	: Entity(glyph(type))
	, type(type)
{
	setColor(isSmallBomb() ? sf::Color(255, 171, 53) : Color::Yellow);
}

std::wstring Item::getAName() const
{
	std::wostringstream oss;

	switch (type)
	{
	case ItemType::Food:
		if (which == kestrelEgg)
		{
			if (count > 1)
				oss << count << translate(L" kestrel eggs", L" яйца пустельги");
			else
				oss << translate(L"a kestrel egg", L"яйцо пустельги");
		}
		else if (which == 1)
		{
			if (isRussian())
				oss << (count > 1 ? std::to_wstring(count) + L" x " : L"") << localize(fruit);
			else if (count == 1)
				oss << (isVowel(fruit) ? L"an " : L"a ") << fruit;
			else
				oss << count << L" " << fruit << L"s";
		}

		else
		{
			if (count == 1)
				oss << translate(L"some food", L"\u0435\u0434\u0430");
			else
				oss << count << translate(L" rations of food", L" \u043f\u043e\u0440\u0446. \u0435\u0434\u044b");
		}
		break;

	case ItemType::Gold:
		oss << count << translate(L" gold pieces", L" \u0437\u043e\u043b.");
		break;

	case ItemType::Bomb:
		if (count > 1)
			oss << count << L" " << translate(L"bombs", L"\u0431\u043e\u043c\u0431");
		else
			oss << translate(L"a bomb", L"\u0431\u043e\u043c\u0431\u0430");
		break;

	case ItemType::SmallBomb:
		if (count > 1)
			oss << count << L" x ";
		oss << translate(L"small bomb", L"\u043c\u0430\u043b\u0430\u044f \u0431\u043e\u043c\u0431\u0430");
		break;

	case ItemType::Amulet:
		oss << translate(L"the Amulet of Yendor", L"\u0410\u043c\u0443\u043b\u0435\u0442 \u0419\u0435\u043d\u0434\u043e\u0440\u0430");
		break;
	}

	return oss.str();
}

ItemType Item::getType() const
{
	return type;
}

bool Item::isBomb() const
{
	return type == ItemType::Bomb || isSmallBomb();
}

bool Item::hasFlag(Flags flag) const
{
	return flags & flag;
}

void Item::addFlag(Flags flag)
{
	flags |= flag;
}

void Item::removeFlag(Flags flag)
{
	flags &= ~flag;
}

void Item::setCount(int count)
{
	this->count = count;
}

int Item::getCount() const
{
	return count;
}

void Item::addCount(int count)
{
	assert(count > 0);
	this->count += count;
}

void Item::reduceCount(int count)
{
	assert(count > 0);
	this->count -= count;
}

int Item::getWhich() const
{
	return which;
}

int Item::getGroup() const
{
	return group;
}

int Item::getLaunch() const
{
	return -1;
}

std::string Item::getDamage() const
{
	return "";
}

std::string Item::getDamageThrown() const
{
	return "";
}

int Item::getHitPlus() const
{
	return 0;
}

int Item::getDamagePlus() const
{
	return 0;
}

int Item::getArmor() const
{
	return 0;
}

int Item::getRingPower() const
{
	return 0;
}

bool Item::isSame(ItemType type, int which) const
{
	return this->type == type && this->which == which;
}

bool Item::isSame(Item& item) const
{
	return type == item.type && which == item.which;
}

bool Item::use(Actor& actor)
{
	if (type == ItemType::Food)
	{
		eat(actor);
		playSound(SoundID::Eat);
	}

	return true;
}

void Item::enchant()
{
	// Do nothing by default
}

void Item::degrade()
{
	// Do nothing by default
}

int Item::ringEat() const
{
	return 0;
}

void Item::eat(Actor& actor)
{
	// HACK: Avoid dynamic_cast
	dynamic_cast<ActorPlayer&>(actor).eatFood();

	if (which == kestrelEgg)
		message(translate(L"You eat the kestrel egg.", L"Вы съедаете яйцо пустельги."), Color::White);
	else if (which == 1)
		message(isRussian() ? std::wstring(L"\u041a\u0430\u043a\u043e\u0439 \u0432\u043a\u0443\u0441\u043d\u044b\u0439 \u0441\u043b\u0438\u0437\u0435\u0432\u0438\u043a!") : L"my, that was a yummy " + fruit + L".", Color::White);

	else
	{
		if (randomInt(100) > 70)
		{
			message(isRussian() ? std::wstring(L"\u0424\u0443, \u043a\u0430\u043a\u0430\u044f \u043d\u0435\u0432\u043a\u0443\u0441\u043d\u0430\u044f \u0435\u0434\u0430.") : actor.chooseStr(L"bummer", L"yuk") + L", this food tastes awful.", Color::White);
			actor.gainExp(1);
		}

		else
			message(isRussian() ? std::wstring(L"\u0412\u043a\u0443\u0441\u043d\u043e!") : actor.chooseStr(L"oh, wow", L"yum") + L", that tasted good.", Color::White);
	}

	--count;
}

void Item::identify()
{
	addFlag(Item::IsKnow);
}

bool Item::isIdentified() const
{
	switch (type)
	{
	case ItemType::Weapon:
	case ItemType::Armor:
	case ItemType::Ring:
	case ItemType::Stick:
		return hasFlag(Item::IsKnow);
	}

	return true;
}

bool Item::isMagic() const
{
	/* potion.c */
	// is_magic: Returns true if an object radiates magic

	switch (type)
	{
	case ItemType::Potion:
	case ItemType::Scroll:
	case ItemType::Stick: // TODO: empty staff or wand?
	case ItemType::Ring:
	case ItemType::Amulet:
		return true;

	case ItemType::Weapon:
		return getHitPlus() > 0 || getDamagePlus() > 0;

	case ItemType::Armor:
		return hasFlag(Item::IsProtected) || getArmor() < 0;
	}

	return false;
}

bool Item::dropCheck(Actor& actor, bool unequip) const
{
	/* things.c */
	// dropcheck: Do special checks for dropping or unweilding|unwearing|unringing

	for (int i = 0; i < Actor::MaxSlot; ++i)
	{
		auto slot = static_cast<Actor::Slot>(i);

		if (actor.getEquipment(slot) == this)
		{
			if (hasFlag(Item::IsCursed))
			{
				Item* item = actor.getEquipment(slot);

				// message(L"you can't.  It appears to be cursed.", Color::White);
				message(isRussian() ? L"\u041f\u043e\u0445\u043e\u0436\u0435, \u043f\u0440\u0435\u0434\u043c\u0435\u0442 \u043f\u0440\u043e\u043a\u043b\u044f\u0442: " + item->getName() + L"." : L"you can't.  Your " + item->getName() + L" appears to be cursed.", Color::White);
				return false;
			}

			else if (unequip)
				actor.setEquipment(slot, nullptr);

			break;
		}
	}

	return true;
}

void Item::repaint()
{
	setChar(glyph(type));
	setColor(isSmallBomb() ? sf::Color(255, 171, 53) : Color::Yellow);
}

void Item::initItems(Rng& rng)
{
	Potion::initColors(rng);
	Scroll::initNames(rng);
	Stick::initMaterials(rng);
	Ring::initStones(rng);
}

Item::Ptr Item::detachOne()
{
	assert(count > 1);
	count -= 1;

	// Potion, scroll, food
	auto item = createItem(type, which);
	item->count = 1;
	item->flags = flags;

	return item;
}

Item::Ptr Item::createItem(ItemType type, int which)
{
	Item::Ptr item = nullptr;

	switch (type)
	{
	case ItemType::Potion:
		item = std::make_unique<Potion>(type);
		item->which = which;
		break;

	case ItemType::Scroll:
		item = std::make_unique<Scroll>(type);
		item->which = which;
		break;

	case ItemType::Food:
		item = std::make_unique<Item>(type);
		item->which = which;
		break;

	case ItemType::Bomb:
	case ItemType::SmallBomb:
		item = std::make_unique<Item>(type);
		item->group = item->isSmallBomb() ? smallBombGroup : bombGroup;
		break;

	case ItemType::Weapon:
		item = Weapon::createWeapon(which);
		break;

	case ItemType::Armor:
		item = Armor::createArmor(which);
		break;

	case ItemType::Ring:
		item = Ring::createRing(which);
		break;

	case ItemType::Stick:
		item = Stick::createStick(which);
		break;
	}

	return item;
}

Item::Ptr Item::createItem(Rng& rng, int& noFood)
{
	/* things.c */
	// new_thing: Return a new thing

	auto type = noFood > 3 ? ItemType::Food : static_cast<ItemType>(pickOne(rng, things));
	Item::Ptr item = nullptr;

	switch (type)
	{
	case ItemType::Potion:
		item = std::make_unique<Potion>(type);
		item->which = Potion::pickOne(rng);
		break;

	case ItemType::Scroll:
		item = std::make_unique<Scroll>(type);
		item->which = Scroll::pickOne(rng);
		break;

	case ItemType::Food:
		noFood = 0;
		item = std::make_unique<Item>(type);
		item->which = rng.getInt(10) > 0 ? 0 : 1;
		break;

	case ItemType::SmallBomb:
		item = createItem(type, 0);
		item->setCount(rng.getInt(3) + 2);
		break;

	case ItemType::Bomb:
		item = createItem(type, 0);
		break;

	case ItemType::Weapon:
	{
		int r = rng.getInt(100);
		int hitPlus = 0;

		if (r < 20) // 10 > 20 (10% > 20%)
			hitPlus -= rng.getInt(3) + 1;
		else if (r < 35) // 15 > 35 (5% > 15%)
			hitPlus += rng.getInt(3) + 1;

		item = Weapon::createWeapon(Weapon::pickOne(rng), hitPlus);
	}
		break;

	case ItemType::Armor:
	{
		int r = rng.getInt(100);
		int ac = 0;

		if (r < 25) // 20 > 25 (20% > 25%)
			ac += rng.getInt(3) + 1;
		else if (r < 43) // 28 > 43 (8% > 18%)
			ac -= rng.getInt(3) + 1;

		item = Armor::createArmor(Armor::pickOne(rng), ac);
	}
		break;

	case ItemType::Ring:
	{
		int power = 0;
		int which = Ring::pickOne(rng);

		switch (which)
		{
		case Ring::Protect:
		case Ring::AddStrength:
		case Ring::AddHit:
		case Ring::AddDamage:
			if ((power = rng.getInt(3)) == 0)
				power = -1;
			break;

		case Ring::Aggravate:
		case Ring::Teleport:
			power = -1;
			break;
		}

		item = Ring::createRing(which, power);
	}
		break;

	case ItemType::Stick:
		item = Stick::createStick(Stick::pickOne(rng));
		break;
	}

	return item;
}

Item::Ptr Item::createGold(int value)
{
	auto item = std::make_unique<Item>(ItemType::Gold);

	item->count = value;
	item->addFlag(Item::IsMany);
	item->group = goldGroup;

	return item;
}

std::wstring Item::getFruit()
{
	return fruit;
}

wchar_t Item::getRandomChar()
{
	// TODO: Add stairs
	return things[randomInt(things.size())].worth;
}

int Item::pickOne(Rng& rng, std::vector<Info>& items)
{
	int totalProb = 0;

	for (const auto& item : items)
		totalProb += item.prob;

	int i = rng.getInt(totalProb); // 100

	for (std::size_t j = 0; j < items.size(); ++j)
	{
		i -= items[j].prob;

		if (i < 0)
			return j;
	}

	return -1; // error
}
