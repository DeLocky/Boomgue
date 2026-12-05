#pragma once

#include "../Item.hpp"

class Stick : public Item
{
	friend class WorldSave;
public:
	enum Type
	{
		Light,
		Invisibility,
		Lightning,
		Fire,
		Cold,
		Polymorph,
		Missile,
		Haste,
		Slow,
		Drain,
		Nothing,
		TeleportAway,
		TeleportTo,
		Cancel,
		MaxSticks
	};

public:
	using Item::Item;
	static std::wstring knownName(int which);

	std::wstring getAName() const override;

	int getCharges() const { return charges; }
	std::string getDamage() const override;
	std::string getDamageThrown() const override;

	// zap
	bool use(Actor& actor) override;

	// void enchant() override;
	
	void identify() override;

	static void initMaterials(Rng& rng);
	static unsigned long long knowledge();
	static void restoreKnowledge(unsigned long long mask);
	
	static Item::Ptr createStick(int which, int charges = 0);

	static int pickOne(Rng& rng);

private:
	int charges = 0;
};
