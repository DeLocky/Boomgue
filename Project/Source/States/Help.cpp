#include "Help.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/Controls.hpp"
#include "../Utility/Language.hpp"

#include <algorithm>

namespace
{
	constexpr int actionCount = static_cast<int>(Controls::actions.size());
	constexpr int rowCount = actionCount + 2;
	constexpr int visibleRows = 14;
}

void Help::handleKeyboard(sf::Keyboard::Key key)
{
	using K = sf::Keyboard;
	if (capturing)
	{
		if (key == K::Escape)
			capturing = false;
		else if (Controls::assign(selected, key))
		{
			capturing = false;
			playSound(SoundID::MenuSelect);
		}
		else
			rejected = true;
		return;
	}

	if (key == K::Escape || key == K::F1)
	{
		stack->popState();
		return;
	}
	if (key == K::Up || key == K::Down || key == K::Numpad8 || key == K::Numpad2)
	{
		const int direction = key == K::Up || key == K::Numpad8 ? -1 : 1;
		selected = (selected + direction + rowCount) % rowCount;
		first = std::clamp(first, std::max(0, selected - visibleRows + 1), selected);
		playSound(SoundID::MenuMove);
	}
	else if (key == K::Enter)
	{
		if (selected < actionCount)
		{
			capturing = true;
			rejected = false;
		}
		else if (selected == actionCount)
			rejected = !Controls::reset();
		else
			stack->popState();
		playSound(SoundID::MenuSelect);
	}
}

void Help::update(sf::Time) {}

void Help::drawAfter()
{
	constexpr int width = 64;
	const int left = (console->getSize().x - width) / 2;
	drawRect(left, 1, width, 23);
	const sf::Color accent(172, 255, 217);
	console->setString(left + 3, 1, translate(L" Controls ", L" Управление "), accent);
	for (int index = first; index < std::min(first + visibleRows, rowCount); ++index)
	{
		const int y = 3 + index - first;
		if (index == selected)
			console->setColor(left + 2, y, width - 4, 1, sf::Color(35, 64, 60));
		if (index < actionCount)
		{
			const auto& action = Controls::actions[index];
			console->setString(left + 4, y, translate(action.english, action.russian));
			console->setString(left + 46, y, capturing && selected == index ? L"..." :
				Controls::name(Controls::assigned(index)), accent);
		}
		else
			console->setString(left + 4, y, index == actionCount ?
				translate(L"Restore defaults", L"Сбросить клавиши") : translate(L"Back", L"Назад"));
	}

	if (capturing)
		console->setString(left + 3, 18, rejected
			? translate(L"Key unavailable or settings could not be saved.", L"Клавиша недоступна или настройки не сохранены.")
			: translate(L"Press a key. Esc cancels.", L"Нажмите новую клавишу. Esc отменяет."), accent);
	else if (rejected)
		console->setString(left + 3, 18, translate(L"Could not save controls.", L"Не удалось сохранить клавиши."), accent);
	else if (first > 0 || first + visibleRows < rowCount)
		console->setString(left + 3, 18, std::to_wstring(selected + 1) + L"/" + std::to_wstring(rowCount), accent);

	console->setString(left + 3, 20, translate(L"Shift + movement: run", L"Shift + движение: бег"));
	console->setString(left + 3, 21, translate(L"F9: bloom    F11: fullscreen    Esc: pause / back",
		L"F9: свечение    F11: полный экран    Esc: пауза / назад"));
}
