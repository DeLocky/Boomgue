#include "BestiaryScreen.hpp"
#include "StateStack.hpp"
#include "../Game/Bestiary.hpp"
#include "../Game/Console.hpp"
#include "../Utility/Language.hpp"
#include "../World/Actor.hpp"

#include <sstream>

namespace
{
	constexpr int width = 72;
	constexpr int height = 25;
	constexpr int columnWidth = 34;
	constexpr int rows = 13;
	constexpr int count = 2 * rows;
	constexpr int firstRow = 2;
	constexpr int backRow = 23;
}

void BestiaryScreen::handleKeyboard(sf::Keyboard::Key key)
{
	switch (key)
	{
	case sf::Keyboard::Up:
		selected = (selected + count) % (count + 1);
		playSound(SoundID::MenuMove);
		break;
	case sf::Keyboard::Down:
		selected = (selected + 1) % (count + 1);
		playSound(SoundID::MenuMove);
		break;
	case sf::Keyboard::Left:
	case sf::Keyboard::Right:
		if (selected < count)
		{
			selected = (selected + rows) % count;
			playSound(SoundID::MenuMove);
		}
		break;
	case sf::Keyboard::Enter:
	case sf::Keyboard::Space:
		if (selected != count)
			break;
		[[fallthrough]];
	case sf::Keyboard::Escape:
		playSound(SoundID::MenuSelect);
		stack->popState();
		break;
	default:
		break;
	}
}

void BestiaryScreen::drawAfter()
{
	const int left = (console->getSize().x - width) / 2;
	drawRect(left, 0, width, height);
	const sf::Color accent(172, 255, 217);
	const auto center = [&](int y, const std::wstring& text)
	{
		console->setString(left + (width - static_cast<int>(text.size())) / 2, y, text, accent);
	};

	center(0, translate(L" Bestiary ", L" \u0411\u0435\u0441\u0442\u0438\u0430\u0440\u0438\u0439 "));
	const auto& order = Actor::getMonsterOrder();
	for (int i = 0; i < count; ++i)
	{
		const auto glyph = static_cast<wchar_t>(order[i]);
		const auto rank = Bestiary::get(glyph, slot);
		const int x = left + 2 + i / rows * columnWidth;
		const int y = firstRow + i % rows;
		const sf::Color color = rank == Bestiary::Knowledge::Hidden ? sf::Color(145, 145, 145) : sf::Color::White;
		if (i == selected)
			console->setColor(x, y, columnWidth - 1, 1, sf::Color(35, 64, 60));
		if (rank == Bestiary::Knowledge::Hidden)
			console->setString(x + 1, y, L"?  ????????????", color);
		else
		{
			console->setChar(x + 1, y, glyph, accent);
			console->setString(x + 4, y, Actor::getMonsterName(glyph), color);
		}
	}

	const auto glyph = selected < count ? static_cast<wchar_t>(order[selected]) : L'\0';
	const auto rank = Bestiary::get(glyph, slot);
	if (rank != Bestiary::Knowledge::Hidden)
	{
		const auto progressText = translate(L"Progress ", L"\u041f\u0440\u043e\u0433\u0440\u0435\u0441\u0441 ")
			+ std::to_wstring(Bestiary::victories(glyph, slot)) + L"/" + std::to_wstring(Bestiary::victoriesToUnlock);
		console->setString(left + 3, 18, progressText, accent);
	}
	if (rank == Bestiary::Knowledge::Defeated)
	{
		console->setString(left + 3, 17, translate(L"Behavior", L"\u041f\u043e\u0432\u0435\u0434\u0435\u043d\u0438\u0435"), accent);
		std::wistringstream text(Bestiary::behavior(glyph));
		std::wstring word, line;
		int y = 19;
		while (text >> word)
		{
			if (!line.empty() && line.size() + word.size() + 1 > width - 6)
			{
				console->setString(left + 3, y++, line);
				line.clear();
			}
			if (!line.empty())
				line += L' ';
			line += word;
		}
		if (!line.empty())
			console->setString(left + 3, y, line);
	}
	if (selected == count)
		console->setColor(left + width / 2 - 7, backRow, 14, 1, sf::Color(35, 64, 60));
	center(backRow, translate(L"[ Back ]", L"[ \u041d\u0430\u0437\u0430\u0434 ]"));
}
