#include "Bestiary.hpp"
#include "WorldSave.hpp"
#include "../Utility/Language.hpp"

#include <array>
#include <filesystem>
#include <fstream>

namespace
{
	using Bestiary::Knowledge;
	// 0 = unseen, 1 = seen, 2 and above = victories + 1 (including legacy saves).
	using Progress = std::array<int, 26>;

	std::filesystem::path progressPath(int slot)
	{
		return WorldSave::dataPath("bestiary-" + std::to_string(slot) + ".txt");
	}

	bool isMonster(wchar_t glyph)
	{
		return glyph >= L'A' && glyph <= L'Z';
	}

	void loadProgress(Progress& loaded, const std::filesystem::path& path)
	{
		std::ifstream file(path);
		char glyph;
		int rank;
		while (file >> glyph >> rank)
		{
			if (!isMonster(glyph) || rank < 1 || rank > Bestiary::victoriesToUnlock + 1)
				continue;
			auto& current = loaded[glyph - 'A'];
			if (rank > current)
				current = rank;
		}
	}

	Progress& progress(int slot)
	{
		static auto data = []
		{
			std::array<Progress, WorldSave::slotCount> loaded{};
			loadProgress(loaded[0], WorldSave::dataPath("bestiary.txt"));
			for (int i = 1; i <= WorldSave::slotCount; ++i)
				loadProgress(loaded[i - 1], progressPath(i));
			return loaded;
		}();
		return data[slot - 1];
	}

	void record(wchar_t glyph, bool defeated)
	{
		if (!isMonster(glyph))
			return;
		const int slot = WorldSave::activeSlot();
		auto& current = progress(slot)[glyph - L'A'];
		const int rank = defeated ? (current < 2 ? 2 : current + 1) : 1;
		if (current >= rank || rank > Bestiary::victoriesToUnlock + 1)
			return;

		current = rank;
		std::ofstream file(progressPath(slot), std::ios::app);
		file << static_cast<char>(glyph) << ' ' << static_cast<int>(rank) << '\n';
	}
}

Bestiary::Knowledge Bestiary::get(wchar_t glyph, int slot)
{
	if (!isMonster(glyph))
		return Knowledge::Hidden;
	const int rank = progress(slot == 0 ? WorldSave::activeSlot() : slot)[glyph - L'A'];
	if (rank == 0)
		return Knowledge::Hidden;
	return rank > victoriesToUnlock ? Knowledge::Defeated : Knowledge::Seen;
}

int Bestiary::victories(wchar_t glyph, int slot)
{
	if (!isMonster(glyph))
		return 0;
	const int rank = progress(slot == 0 ? WorldSave::activeSlot() : slot)[glyph - L'A'];
	return rank > 1 ? rank - 1 : 0;
}

void Bestiary::see(wchar_t glyph)
{
	record(glyph, false);
}

void Bestiary::defeat(wchar_t glyph)
{
	record(glyph, true);
}

const wchar_t* Bestiary::behavior(wchar_t glyph)
{
	static constexpr const wchar_t* descriptions[][2] = {
		{ L"Rusts the hero's equipped armor on a successful attack.", L"При попадании может испортить надетый доспех." },
		{ L"Flies and may take an extra step. Half of its movement attempts instead choose a random direction.", L"Летает и может сделать лишний шаг. В половине попыток движения выбирает случайное направление." },
		{ L"A melee fighter with up to three strikes in one attack.", L"В ближнем бою наносит до трёх ударов за атаку." },
		{ L"Delivers up to three strong melee strikes. It has no ranged breath attack in this version.", L"Наносит до трёх сильных ударов вблизи." },
		{ L"An aggressive early foe that closes in and attacks in melee.", L"Агрессивный противник ранних этажей. Преследует героя и атакует вблизи." },
		{ L"Grabs the hero and prevents movement. Damage from its grasp grows with repeated hits.", L"Хватает героя и мешает уйти. Урон от захвата растёт с каждым попаданием." },
		{ L"A flying melee fighter that may take an extra step when it is far from the hero.", L"Летает и бьёт вблизи. На расстоянии от героя может сделать дополнительный шаг." },
		{ L"An aggressive melee fighter with one heavy blow.", L"Агрессивный боец с одним сильным ударом вблизи." },
		{ L"Freezes the hero, preventing actions. A sufficiently long freeze can be fatal.", L"Замораживает героя и лишает его ходов. Долгая заморозка может убить." },
		{ L"A deep-dungeon foe with two powerful melee strikes.", L"Противник глубоких этажей с двумя мощными ударами вблизи." },
		{ L"A hostile flier that may move twice in one turn when away from the hero.", L"Агрессивная птица. На расстоянии от героя может двигаться дважды за ход." },
		{ L"Steals gold on a successful hit, then disappears.", L"При попадании крадёт золото и исчезает." },
		{ L"Its gaze can confuse the hero unless the hero resists magic.", L"Может взглядом сбить героя с толку, если тот не сопротивляется магии." },
		{ L"Steals a random unequipped item from the pack, then disappears.", L"Крадёт случайный неэкипированный предмет из рюкзака и исчезает." },
		{ L"Starts chasing once its tile becomes visible. It fights at close range.", L"Начинает погоню, когда его клетка попадает в поле зрения. Атакует вблизи." },
		{ L"Invisible without see-invisible effects. It sometimes moves in a random direction.", L"Невидим без способности видеть невидимых. Иногда выбирает случайное направление." },
		{ L"An aggressive melee fighter that strikes twice.", L"Агрессивный противник, дважды бьёт в ближнем бою." },
		{ L"Its venomous bite can reduce strength by one. Poison resistance can prevent this.", L"Ядовитый укус может снять одну единицу силы. От этого защищает сопротивление яду." },
		{ L"An aggressive early foe with a single bite.", L"Агрессивный противник ранних этажей, атакует одним укусом." },
		{ L"An aggressive fighter that can strike three times in melee.", L"Агрессивный боец с тремя ударами в ближнем бою." },
		{ L"A heavily defended enemy with three strong melee strikes.", L"Хорошо защищённый противник с тремя сильными ударами вблизи." },
		{ L"A successful hit has a 30% chance to drain 1d3 maximum HP.", L"При попадании с вероятностью 30% уменьшает максимум здоровья на 1d3." },
		{ L"A successful hit has a 15% chance to drain a level and maximum HP.", L"При попадании с вероятностью 15% отнимает уровень и часть максимума здоровья." },
		{ L"Disguises itself as an item and can reveal itself in combat.", L"Маскируется под предмет и может раскрыться в бою." },
		{ L"A melee fighter with two strikes.", L"Дважды бьёт в ближнем бою." },
		{ L"An aggressive undead foe with one heavy melee strike.", L"Агрессивный мертвец с одним сильным ударом вблизи." },
	};
	return isMonster(glyph) ? descriptions[glyph - L'A'][isRussian() ? 1 : 0] : L"";
}
