#pragma once

#include <SFML/Window/Keyboard.hpp>
#include <SFML/System/Time.hpp>

#include <memory>

class StateStack;
class Console;

// One screen of the game (title, help, game over ...).
// States are kept in StateStack, only the top one gets the keyboard.
class State
{
public:
	using Ptr = std::unique_ptr<State>;

public:
	virtual ~State() = default;

	virtual void handleKeyboard(sf::Keyboard::Key key) = 0;
	virtual void update(sf::Time dt);
	virtual void draw() = 0;

	static void initialize(StateStack& stack, Console& console);

protected:
	static bool isShiftPressed();
	static bool isModifierKey(sf::Keyboard::Key key);

protected:
	static StateStack* stack;
	static Console* console;
};
