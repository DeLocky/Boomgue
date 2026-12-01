#pragma once

#include "State.hpp"

#include <array>

class Console;

class Title : public State
{
public:
	enum class Screen { Main, Settings, Pause, GameOver };

	explicit Title(Screen screen = Screen::Main);
	static void drawArtwork(Console& console, sf::Uint8 opacity = 255, int verticalOffset = 0);

	void handleKeyboard(sf::Keyboard::Key key) override;
	void update(sf::Time dt) override;
	void drawBefore() override;
	void drawAfter() override;
	bool blocksUpdatesBelow() const override;

private:
	struct Menu
	{
		const wchar_t* heading;
		std::array<const wchar_t*, 4> options;
		int count;
	};

	Menu getMenu() const;
	bool isTitleMenu() const;
	int panelTop() const;
	void activateSelection();

	Screen screen;
	Screen settingsReturn = Screen::Main;
	int selected = 0;
	int recentWorld = 0;
	unsigned saveRevision = 0;
	bool loadFailed = false;
};