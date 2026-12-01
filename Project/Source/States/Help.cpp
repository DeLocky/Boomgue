#include "Help.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Utility/Language.hpp"

namespace
{
	constexpr int width = 72;
	constexpr int height = 20;
	constexpr int backRow = 17;
}

void Help::handleKeyboard(sf::Keyboard::Key key)
{
	switch (key)
	{
	case sf::Keyboard::Escape:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
	case sf::Keyboard::F1:
	case sf::Keyboard::Enter:
		playSound(SoundID::MenuSelect);
		stack->popState();
		break;
	case sf::Keyboard::Slash:
		if (sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::RShift))
		{
			playSound(SoundID::MenuSelect);
			stack->popState();
		}
		break;
	default:
		break;
	}
}

void Help::update(sf::Time)
{
}

void Help::drawAfter()
{
	const auto size = console->getSize();
	const int left = (size.x - width) / 2;
	const int top = (size.y - height) / 2;
	drawRect(left, top, width, height);
	const sf::Color accent(172, 255, 217);
	const auto centered = [&](int y, const std::wstring& text)
	{
		console->setString(left + (width - static_cast<int>(text.size())) / 2, y, text, accent);
	};
	centered(top, translate(L" Controls ", L" \u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435 "));
	struct Row { const wchar_t* keys; const wchar_t* action; };
	const Row rows[] = {
		{ translate(L"Arrow keys", L"\u0421\u0442\u0440\u0435\u043b\u043a\u0438"), translate(L"Move or attack", L"\u0414\u0432\u0438\u0436\u0435\u043d\u0438\u0435 \u0438\u043b\u0438 \u0430\u0442\u0430\u043a\u0430") },
		{ translate(L"Shift + arrows", L"Shift + \u0441\u0442\u0440\u0435\u043b\u043a\u0438"), translate(L"Run", L"\u0411\u0435\u0433") },
		{ L"Numpad 1-4 / 6-9", translate(L"Move, including diagonals", L"\u0414\u0432\u0438\u0436\u0435\u043d\u0438\u0435, \u0432 \u0442\u043e\u043c \u0447\u0438\u0441\u043b\u0435 \u043f\u043e \u0434\u0438\u0430\u0433\u043e\u043d\u0430\u043b\u0438") },
		{ L"Space / Enter", translate(L"Pick up an item or use stairs", L"\u041f\u043e\u0434\u043d\u044f\u0442\u044c \u043f\u0440\u0435\u0434\u043c\u0435\u0442 \u0438\u043b\u0438 \u043f\u0440\u043e\u0439\u0442\u0438 \u043f\u043e \u043b\u0435\u0441\u0442\u043d\u0438\u0446\u0435") },
		{ L"E / Insert / Num 0", translate(L"Inventory", L"\u0418\u043d\u0432\u0435\u043d\u0442\u0430\u0440\u044c") },
		{ L"A / D / T", translate(L"Use / drop / throw an item", L"\u0418\u0441\u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u044c / \u0432\u044b\u0431\u0440\u043e\u0441\u0438\u0442\u044c / \u043c\u0435\u0442\u043d\u0443\u0442\u044c \u043f\u0440\u0435\u0434\u043c\u0435\u0442") },
		{ L"B", translate(L"Quick throw: bomb", L"\u0411\u044b\u0441\u0442\u0440\u044b\u0439 \u0431\u0440\u043e\u0441\u043e\u043a \u0431\u043e\u043c\u0431\u044b") },
		{ L"F", translate(L"Repeat the last weapon throw", L"\u041f\u043e\u0432\u0442\u043e\u0440\u0438\u0442\u044c \u0431\u0440\u043e\u0441\u043e\u043a \u043e\u0440\u0443\u0436\u0438\u044f") },
		{ L"G / ,", translate(L"Pick up an item", L"\u041f\u043e\u0434\u043d\u044f\u0442\u044c \u043f\u0440\u0435\u0434\u043c\u0435\u0442") },
		{ L"Z / . / Num 5", translate(L"Wait one turn", L"\u041f\u0440\u043e\u043f\u0443\u0441\u0442\u0438\u0442\u044c \u0445\u043e\u0434") },
		{ L"< / >", translate(L"Go up / down stairs", L"\u041f\u043e\u0434\u043d\u044f\u0442\u044c\u0441\u044f / \u0441\u043f\u0443\u0441\u0442\u0438\u0442\u044c\u0441\u044f \u043f\u043e \u043b\u0435\u0441\u0442\u043d\u0438\u0446\u0435") },
		{ L"F1 / ?", translate(L"Controls", L"\u0421\u043f\u0440\u0430\u0432\u043a\u0430 \u043f\u043e \u0443\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u044e") },
		{ L"F9", translate(L"Toggle bloom", L"\u0412\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0438\u043b\u0438 \u0432\u044b\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0441\u0432\u0435\u0447\u0435\u043d\u0438\u0435") },
		{ L"F11", translate(L"Toggle fullscreen", L"\u041f\u043e\u043b\u043d\u043e\u044d\u043a\u0440\u0430\u043d\u043d\u044b\u0439 \u0440\u0435\u0436\u0438\u043c") },
		{ L"Esc", translate(L"Pause", L"\u041f\u0430\u0443\u0437\u0430") },
	};
	int y = top + 2;
	for (const auto& row : rows)
	{
		console->setString(left + 2, y, row.keys, accent);
		console->setString(left + 22, y++, row.action);
	}
	centered(top + backRow, translate(L"[ Back ]", L"[ \u041d\u0430\u0437\u0430\u0434 ]"));
}
