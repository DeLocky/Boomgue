#include "State.hpp"

StateStack* State::stack = nullptr;
Console* State::console = nullptr;

void State::update(sf::Time dt)
{
}

void State::initialize(StateStack& stack, Console& console)
{
	State::stack = &stack;
	State::console = &console;
}

bool State::isShiftPressed()
{
	return sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift);
}

bool State::isModifierKey(sf::Keyboard::Key key)
{
	switch (key)
	{
	case sf::Keyboard::Key::LControl:
	case sf::Keyboard::Key::LShift:
	case sf::Keyboard::Key::LAlt:
	case sf::Keyboard::Key::LSystem:
	case sf::Keyboard::Key::RControl:
	case sf::Keyboard::Key::RShift:
	case sf::Keyboard::Key::RAlt:
	case sf::Keyboard::Key::RSystem:
	case sf::Keyboard::Key::Menu:
		return true;

	default:
		return false;
	}
}
