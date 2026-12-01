#pragma once
#include <SFML/Window/Keyboard.hpp>
#include <array>
#include <string>

namespace Controls
{
	using Key = sf::Keyboard::Key;
	struct Binding { Key action; const wchar_t* english; const wchar_t* russian; };
	inline constexpr std::array<Binding, 19> actions = {{
		{sf::Keyboard::Up, L"Move up", L"Движение вверх"},
		{sf::Keyboard::Down, L"Move down", L"Движение вниз"},
		{sf::Keyboard::Left, L"Move left", L"Движение влево"},
		{sf::Keyboard::Right, L"Move right", L"Движение вправо"},
		{sf::Keyboard::Home, L"Move up-left", L"По диагонали вверх-влево"},
		{sf::Keyboard::PageUp, L"Move up-right", L"По диагонали вверх-вправо"},
		{sf::Keyboard::End, L"Move down-left", L"По диагонали вниз-влево"},
		{sf::Keyboard::PageDown, L"Move down-right", L"По диагонали вниз-вправо"},
		{sf::Keyboard::Space, L"Interact with tile", L"Действие на клетке"},
		{sf::Keyboard::E, L"Inventory", L"Инвентарь"},
		{sf::Keyboard::A, L"Use item", L"Использовать предмет"},
		{sf::Keyboard::D, L"Drop item", L"Выбросить предмет"},
		{sf::Keyboard::T, L"Throw item", L"Метнуть предмет"},
		{sf::Keyboard::B, L"Quick bomb throw", L"Быстрый бросок бомбы"},
		{sf::Keyboard::F, L"Repeat weapon throw", L"Повтор броска оружия"},
		{sf::Keyboard::G, L"Pick up item", L"Поднять предмет"},
		{sf::Keyboard::Z, L"Wait a turn", L"Пропустить ход"},
		{sf::Keyboard::F1, L"Open controls", L"Открыть управление"},
		{sf::Keyboard::O, L"Upgrade tree", L"Дерево прокачки"},
	}};
	Key assigned(std::size_t row);
	Key canonical(Key physical);
	bool assign(std::size_t row, Key physical);
	bool reset();
	std::wstring name(Key key);
}
