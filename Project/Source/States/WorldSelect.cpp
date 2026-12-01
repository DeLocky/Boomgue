#include "WorldSelect.hpp"
#include "BestiaryScreen.hpp"
#include "Play.hpp"
#include "StateStack.hpp"
#include "Title.hpp"
#include "../Game/Console.hpp"
#include "../Utility/Language.hpp"

WorldSelect::WorldSelect(bool forBestiary)
	: forBestiary(forBestiary)
{
	const int recent = WorldSave::mostRecent();
	slot = recent > 0 ? recent : WorldSave::activeSlot();
	for (int i = 1; i <= WorldSave::slotCount; ++i)
	{
		summaries[i - 1] = WorldSave::inspect(i);
		occupied[i - 1] = WorldSave::exists(i);
	}
}

bool WorldSelect::openWorld(int slot, bool resume)
{
	if (!stack->saveProgress())
		return false;
	try
	{
		auto play = std::make_unique<Play>(slot, resume);
		stack->clearStates();
		stack->pushState(std::move(play));
		return true;
	}
	catch (...)
	{
		return false;
	}
}

void WorldSelect::handleKeyboard(sf::Keyboard::Key key)
{
	failed = false;
	const auto& summary = summaries[slot - 1];
	const bool canResume = summary && summary->alive();
	const int options = page == Page::Actions && canResume ? 3 : 2;
	switch (key)
	{
	case sf::Keyboard::Escape:
		playSound(SoundID::MenuSelect);
		if (page == Page::Slots)
			stack->popState();
		else if (page == Page::Delete)
		{
			page = Page::Actions;
			option = 0;
		}
		else
			page = Page::Slots;
		return;
	case sf::Keyboard::Up:
	case sf::Keyboard::Left:
	case sf::Keyboard::Numpad4:
	case sf::Keyboard::Numpad8:
	case sf::Keyboard::Down:
	case sf::Keyboard::Right:
	case sf::Keyboard::Numpad6:
	case sf::Keyboard::Numpad2:
	{
		const int direction = (key == sf::Keyboard::Up || key == sf::Keyboard::Numpad8 || key == sf::Keyboard::Left || key == sf::Keyboard::Numpad4) ? -1 : 1;
		if (page == Page::Slots)
			slot = (slot - 1 + direction + WorldSave::slotCount) % WorldSave::slotCount + 1;
		else
			option = (option + direction + options) % options;
		playSound(SoundID::MenuMove);
		return;
	}
	case sf::Keyboard::Enter:
	case sf::Keyboard::Space:
		playSound(SoundID::MenuSelect);
		break;
	default:
		return;
	}

	if (page == Page::Slots)
	{
		if (forBestiary)
			stack->pushState(std::make_unique<BestiaryScreen>(slot));
		else if (occupied[slot - 1])
		{
			page = Page::Actions;
			option = 0;
		}
		else
		{
			page = Page::ConfirmPlay;
			option = 0;
		}
	}
	else if (page == Page::ConfirmPlay)
	{
		if (option == 0)
			failed = !openWorld(slot, false);
		else
			page = Page::Slots;
	}
	else if (page == Page::Actions)
	{
		if (option == options - 1)
			page = Page::Slots;
		else if (canResume && option == 0)
			failed = !openWorld(slot, true);
		else
		{
			page = Page::Delete;
			option = 0;
		}
	}
	else if (option == 0)
	{
		page = Page::Actions;
		option = 0;
	}
	else if (WorldSave::erase(slot))
	{
		summaries[slot - 1].reset();
		occupied[slot - 1] = false;
		page = Page::Slots;
	}
	else
		failed = true;
}

void WorldSelect::drawBefore()
{
	console->clear();
}

void WorldSelect::drawAfter()
{
	console->clear();
	const auto size = console->getSize();
	constexpr int cardWidth = 22;
	constexpr int cardGap = 3;
	constexpr int top = 4;
	constexpr int bottom = 20;
	const int left = (size.x - (3 * cardWidth + 2 * cardGap)) / 2;

	const sf::Color ivory(233, 232, 224);
	const sf::Color silver(168, 177, 186);
	const sf::Color brass(212, 178, 121);
	const sf::Color danger(236, 147, 136);

	const auto centered = [&](int x, int width, int y, const std::wstring& text, sf::Color color)
	{
		console->setString(x + (width - static_cast<int>(text.size())) / 2 - 1, y, L" " + text + L" ", color);
	};

	Title::drawArtwork(*console, 72);

	centered(0, size.x, 1, forBestiary ? translate(L"Bestiary", L"Бестиарий") :
		translate(L"Select a world", L"Выбор мира"), ivory);

	for (int i = 0; i < WorldSave::slotCount; ++i)
	{
		const int x = left + i * (cardWidth + cardGap);
		const bool focused = i + 1 == slot;
		const auto& info = summaries[i];
		const sf::Color edge = focused ? brass : sf::Color(125, 125, 125);
		for (int column = x + 1; column < x + cardWidth - 1; ++column)
		{
			console->setChar(column, top, L'-', edge);
			console->setChar(column, bottom, L'-', edge);
		}
		for (int y = top + 1; y < bottom; ++y)
		{
			console->setChar(x, y, L'|', edge);
			console->setChar(x + cardWidth - 1, y, L'|', edge);
		}
		console->setChar(x, top, L'+', edge);
		console->setChar(x + cardWidth - 1, top, L'+', edge);
		console->setChar(x, bottom, L'+', edge);
		console->setChar(x + cardWidth - 1, bottom, L'+', edge);

		const auto stat = [](const wchar_t* label, int value)
		{
			return std::wstring(label) + L" " + std::to_wstring(value);
		};
		if (info)
		{
			centered(x, cardWidth, 5, stat(translate(L"Level", L"Уровень"), info->level), ivory);
			centered(x, cardWidth, 6, stat(translate(L"HP", L"ОЗ"), info->hp)
				+ L"/" + std::to_wstring(info->maxHp), ivory);
			centered(x, cardWidth, 7, stat(translate(L"Str", L"Сила"), info->strength), silver);
			centered(x, cardWidth, 8, stat(L"$", info->gold), silver);

			const int mapX = x + (cardWidth - WorldSave::previewWidth) / 2;
			for (int y = 0; y < WorldSave::previewHeight; ++y)
				for (int column = 0; column < WorldSave::previewWidth; ++column)
				{
					const char glyph = info->preview[y][column];
					if (glyph != ' ')
						console->setChar(mapX + column, 9 + y, glyph,
							glyph == '@' ? (focused ? brass : ivory) : sf::Color(141, 155, 166));
				}

			centered(x, cardWidth, 17, info->alive() ? stat(translate(L"Floor", L"Этаж"), info->depth) :
				translate(L"Hero died", L"Герой погиб"), info->alive() ? silver : danger);
		}
		else
			centered(x, cardWidth, 12, occupied[i] ? translate(L"Save unavailable", L"Недоступно") :
				forBestiary ? translate(L"Empty", L"Пусто") : translate(L"Play", L"Играть"), silver);

		const auto worldName = std::wstring(translate(L"World ", L"Мир ")) + std::to_wstring(i + 1);
		centered(x, cardWidth, 19, focused ? L"< " + worldName + L" >" : worldName, focused ? brass : ivory);
	}

	const auto action = [&](int index, int count, const wchar_t* label, bool warning = false)
	{
		constexpr int actionWidth = 22;
		const bool focused = option == index;
		const int x = (size.x - actionWidth * count) / 2 + index * actionWidth;
		const std::wstring text = focused ? L"> " + std::wstring(label) + L" <" : label;
		if (focused)
			console->setColor(x + 1, 23, actionWidth - 2, 1, sf::Color(43, 43, 43));
		centered(x, actionWidth, 23, text, warning ? danger : focused ? ivory : silver);
	};
	if (page == Page::ConfirmPlay)
	{
		centered(0, size.x, 22, translate(L"Start a new game in this world?", L"Начать новую игру в этом мире?"), brass);
		action(0, 2, translate(L"Play", L"Играть"));
		action(1, 2, translate(L"Cancel", L"Отмена"));
	}
	else if (page == Page::Actions)
	{
		const auto& info = summaries[slot - 1];
		const bool canResume = info && info->alive();
		const int count = canResume ? 3 : 2;
		if (canResume)
			action(0, count, translate(L"Continue", L"Продолжить"));
		action(canResume ? 1 : 0, count, translate(L"Delete game", L"Удалить игру"), true);
		action(count - 1, count, translate(L"Back", L"Назад"));
	}
	else if (page == Page::Delete)
	{
		centered(0, size.x, 22, translate(L"Delete this saved game?", L"Удалить сохранение этого мира?"), danger);
		action(0, 2, translate(L"Cancel", L"Отмена"));
		action(1, 2, translate(L"Delete game", L"Удалить игру"), true);
	}
	if (failed)
		centered(0, size.x, 21, page == Page::Delete ? translate(L"Could not delete the save.", L"Не удалось удалить сохранение.")
			: translate(L"Could not open this world.", L"Не удалось открыть этот мир."), danger);
}
