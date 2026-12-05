#pragma once

#include "../Game/GameObject.hpp"

#include <SFML/Window/Keyboard.hpp>
#include <SFML/System/Time.hpp>
#include <SFML/System/Vector2.hpp>

#include <memory>

class StateStack;
class Console;
namespace sf { class RenderTarget; }

class State : public GameObject
{
public:
	using Ptr = std::unique_ptr<State>;

public:
	virtual ~State() = default;

	virtual void handleKeyboard(sf::Keyboard::Key key) = 0;
	virtual void toggleDeveloperScreen() {}
	virtual bool isDeveloperScreen() const { return false; }
	virtual void update(sf::Time dt) = 0;
	virtual void drawBefore();
	virtual void drawScene(sf::RenderTarget&) {}
	virtual void drawAfter();
	virtual void drawOverlay(sf::RenderTarget&) {}
	virtual bool blocksUpdatesBelow() const { return false; }
	virtual bool isRebinding() const { return false; }
	virtual bool canSaveProgress() const { return true; }
	virtual bool saveProgress() { return true; }

	static void initialize(StateStack& stack, Console& console);

protected:
	void drawRect(int left, int top, int width, int height);

protected:
	static StateStack* stack;
	static Console* console;
};
