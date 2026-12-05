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
		{ L"Hovers and enters a fear phase after attacking. It moves out diagonally and circles the hero for two turns, then approaches one tile per turn. If it cannot retreat, after its next attack it has a 50% chance to fly past the hero when the landing tile is free.", L"Парит. После атаки впадает в страх: отлетает по диагонали и два хода кружит вокруг героя. Когда страх проходит, приближается по одной клетке за ход. Если отступить некуда, после следующей атаки с вероятностью 50% перелетает за спину героя, если клетка там свободна." },
		{ L"Checks the hero’s final tile for a straight shot. It carries three arrows and takes up to two turns to find a firing position. It switches to melee after a hit, the last arrow, two failed turns of repositioning, or when the hero comes within two tiles.", L"Проверяет конечную клетку героя для прямого выстрела. Носит три стрелы и тратит до двух ходов на поиск позиции. Переходит в ближний бой после попадания, последней стрелы, двух неудачных ходов поиска или если герой подошёл на две клетки или ближе." },
		{ L"Delivers up to three strong melee strikes. It has no ranged breath attack in this version.", L"Наносит до трёх сильных ударов вблизи." },
		{ L"Runs up to two tiles in a room when the hero is at least three tiles away, and moves one tile in corridors. It pecks along a row or column and picks a random diagonal on a miss. If blocked, it can clip another monster or hit a wall and lose a turn.", L"В комнате пробегает до двух клеток за ход, пока герой в трёх клетках или дальше. В коридоре идёт по одной. Клюёт по горизонтали или вертикали, а при промахе выбирает случайную диагональ. Если путь занят, задевает другого монстра или ударяется о стену и пропускает ход." },
		{ L"Grabs the hero and prevents movement. Damage from its grasp grows with repeated hits.", L"Хватает героя и мешает уйти. Урон от захвата растёт с каждым попаданием." },
		{ L"A flying melee fighter that may take an extra step when it is far from the hero.", L"Летает и бьёт вблизи. На расстоянии от героя может сделать дополнительный шаг." },
		{ L"An aggressive melee fighter with one heavy blow.", L"Агрессивный боец с одним сильным ударом вблизи." },
		{ L"Freezes the hero, preventing actions. A sufficiently long freeze can be fatal.", L"Замораживает героя и лишает его ходов. Долгая заморозка может убить." },
		{ L"A deep-dungeon foe with two powerful melee strikes.", L"Противник глубоких этажей с двумя мощными ударами вблизи." },
		{ L"Hunts within five tiles of its nest. When it hears the hero's footsteps, it wakes immediately within two tiles, otherwise it has a 50% chance per turn. If the hero comes within two tiles of its nest, it keeps fighting until the hero moves more than three tiles from it. Guards its eggs by occupying the nest. It can strike on the same turn if it reaches the hero before its second step. After a normal attack, it returns to the nest and rests for two turns.", L"Охотится в пределах пяти клеток от гнезда. Если слышит шаги героя, просыпается сразу в двух клетках или ближе, в остальной зоне шанс 50% за ход. Если герой подходит на две клетки к гнезду, она продолжает бой, пока герой не отойдёт от гнезда дальше трёх клеток. Защищая яйца, занимает клетку гнезда. Бьёт в том же ходу, если достигает соседней с героем клетки до второго шага. После обычной атаки возвращается в гнездо и отдыхает два хода." },
		{ L"Steals gold on a successful hit, then disappears.", L"При попадании крадёт золото и исчезает." },
		{ L"Its gaze can confuse the hero unless the hero resists magic.", L"Может взглядом сбить героя с толку, если тот не сопротивляется магии." },
		{ L"Steals a random unequipped item from the pack, then disappears.", L"Крадёт случайный неэкипированный предмет из рюкзака и исчезает." },
		{ L"Starts chasing once its tile becomes visible. It fights at close range.", L"Начинает погоню, когда его клетка попадает в поле зрения. Атакует вблизи." },
		{ L"Invisible without see-invisible effects. It sometimes moves in a random direction.", L"Невидим без способности видеть невидимых. Иногда выбирает случайное направление." },
		{ L"An aggressive melee fighter that strikes twice.", L"Агрессивный противник, дважды бьёт в ближнем бою." },
		{ L"Keeps its distance and coils near an exit or in a corner. Enters passages only in pursuit. Wags its tail before a venomous bite. Stops out of sight and sleeps after two turns.", L"Держит дистанцию, кружит у выхода или в углу. Входит в проходы только в погоне. Перед ядовитым укусом вертит хвостом. Вне видимости стоит и засыпает через два хода." },
		{ L"Coils near an exit or in a corner. Warns at three tiles and pursues at two. Stops out of sight and sleeps after two turns.", L"Кружит у выхода или в углу. Предупреждает с трёх клеток, преследует с двух. Вне видимости стоит и засыпает через два хода." },
		{ L"An aggressive fighter that can strike three times in melee.", L"Агрессивный боец с тремя ударами в ближнем бою." },
		{ L"Telegraphs a horizontal or vertical charge from at least two tiles away. A hit pushes and immobilizes for a turn. On a miss, stops one tile beyond the target if clear.", L"Готовит таран с двух клеток и дальше по горизонтали или вертикали. При попадании отбрасывает и обездвиживает на ход. При промахе останавливается на клетку дальше цели, если путь открыт." },
		{ L"A successful hit has a 30% chance to drain 1d3 maximum HP.", L"При попадании с вероятностью 30% уменьшает максимум здоровья на 1d3." },
		{ L"A successful hit has a 15% chance to drain a level and maximum HP.", L"При попадании с вероятностью 15% отнимает уровень и часть максимума здоровья." },
		{ L"Disguises itself as an item and can reveal itself in combat.", L"Маскируется под предмет и может раскрыться в бою." },
		{ L"A melee fighter with two strikes.", L"Дважды бьёт в ближнем бою." },
		{ L"An aggressive undead foe with one heavy melee strike.", L"Агрессивный мертвец с одним сильным ударом вблизи." },
	};
	return isMonster(glyph) ? descriptions[glyph - L'A'][isRussian() ? 1 : 0] : L"";
}
