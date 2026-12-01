#pragma once

#include "State.hpp"
#include "../Utility/Direction.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <functional>
#include <vector>

class Item;

class ThrowOrZap : public State
{
public:
	using Callback = std::function<std::unique_ptr<Item>(Direction)>;

public:
	explicit ThrowOrZap(Callback callback);
	ThrowOrZap(std::unique_ptr<Item> object, Direction dir);

	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawBefore() override;
	bool blocksUpdatesBelow() const override { return true; }
	bool canSaveProgress() const override { return !object && blast.empty(); }

private:
	void startBlast(sf::Vector2i center);
	void finishBlast();

private:
	Callback callback;
	std::unique_ptr<Item> object = nullptr;
	Direction dir;
	sf::Time elapsedTime;
	std::vector<sf::Vector2i> blast;
	bool smallBlast = false;
	bool spark = false;
};
