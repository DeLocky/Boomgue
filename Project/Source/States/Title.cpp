#include "Title.hpp"
#include "Play.hpp"
#include "Help.hpp"
#include "BestiaryScreen.hpp"
#include "WorldSelect.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/Status.hpp"
#include "../World/World.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../Utility/Language.hpp"


namespace
{
	constexpr int panelWidth = 40;
	constexpr int panelHeight = 11;
	constexpr int firstOptionOffset = 2;
	constexpr int optionSpacing = 2;
}

void Title::drawArtwork(Console& console, sf::Uint8 opacity, int verticalOffset)
{
	// Seven small serif letterforms, on the same 80-column character grid as the old title.
	constexpr const char* letters[][11] = {
		{ "######## ", " #### ###", "  ##   ##", "  ##   ##", "  ###### ",
		  "  ##  ###", "  ##   ##", "  ##   ##", "  ##  ###", "######## ", "         " }, // B
		{ "  #####  ", " ####### ", "###   ###", "##     ##", "##     ##",
		  "##     ##", "##     ##", "##     ##", "###   ###", " ####### ", "  #####  " }, // O
		{ "  #####  ", " ####### ", "###   ###", "##     ##", "##     ##",
		  "##     ##", "##     ##", "##     ##", "###   ###", " ####### ", "  #####  " }, // O
		{ "###   ###", "#### ####", " ## # ## ", " ## # ## ", " ## # ## ",
		  " ##   ## ", " ##   ## ", " ##   ## ", " ##   ## ", "###   ###", "         " }, // M
		{ "  ###### ", " ###  ###", "###    ##", "##       ", "##       ",
		  "##   ####", "##    ###", "##     ##", "###   ###", " ####### ", "  #####  " }, // G
		{ "###   ###", "###   ###", " ##   ## ", " ##   ## ", " ##   ## ",
		  " ##   ## ", " ##   ## ", " ##   ## ", " ### ### ", "  #####  ", "   ###   " }, // U
		{ "#########", " ###   ##", "  ##    #", "  ##     ", "  ##  #  ",
		  "  #####  ", "  ##  #  ", "  ##     ", "  ##    #", " ########", "#########" }, // E
	};
	const sf::Color orange(255, 139, 18);
	const sf::Color gold(255, 222, 117);
	const sf::Color shade(158, 53, 12);
	const auto put = [&console, opacity, verticalOffset](int x, int y, sf::Color color)
	{
		// Fixed glyph selection keeps the original alphanumeric texture without flicker.
		color.a = opacity;
		console.setChar(x, y + verticalOffset, L'A' + (x * 19 + y * 11) % 26, color);
	};

	// The shallow gold arch under the word follows the original title composition.
	for (int x = 10; x <= 69; ++x)
	{
		const int distance = 2 * x - 79;
		const int y = 11 + distance * distance / 850;
		put(x, y + 1, shade);
		put(x, y, orange);
	}

	for (int letter = 0; letter < 7; ++letter)
	{
		const int left = 5 + letter * 10;
		const int top = letter == 0 || letter == 6 ? 1 : 0;
		for (int y = 0; y < 11; ++y)
			for (int x = 0; x < 9; ++x)
				if (letters[letter][y][x] == '#')
					put(left + x + 1, top + y + 1, shade);

		for (int y = 0; y < 11; ++y)
			for (int x = 0; x < 9; ++x)
				if (letters[letter][y][x] == '#')
					put(left + x, top + y,
						y == 0 || letters[letter][y - 1][x] == ' ' ? gold : orange);
	}
}

Title::Title(Screen screen)
	: screen(screen)
{
	if (screen != Screen::Main)
		return;

	recentWorld = WorldSave::mostRecent();
	saveRevision = WorldSave::revision();
	getLog().clear();
	getStatus().clear();
	BloomEffect::hallucination = true;

}

Title::Menu Title::getMenu() const
{
	switch (screen)
	{
	case Screen::Settings:
		return { translate(L"Settings", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438"),
			{ translate(L"Language: English", L"\u042f\u0437\u044b\u043a: \u0420\u0443\u0441\u0441\u043a\u0438\u0439"),
			  translate(L"Controls", L"\u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435"),
			  translate(L"Bestiary", L"\u0411\u0435\u0441\u0442\u0438\u0430\u0440\u0438\u0439"),
			  translate(L"Back", L"\u041d\u0430\u0437\u0430\u0434") }, 4 };
	case Screen::Pause:
		return { translate(L"Paused", L"\u041f\u0430\u0443\u0437\u0430"), {
			translate(L"Resume", L"\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c"),
			translate(L"Settings", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438"),
			translate(L"Return to menu", L"\u0412\u0435\u0440\u043d\u0443\u0442\u044c\u0441\u044f \u0432 \u043c\u0435\u043d\u044e") }, 3 };
	case Screen::GameOver:
		return { translate(L"You died", L"\u0412\u044b \u043f\u043e\u0433\u0438\u0431\u043b\u0438"),
			{ translate(L"New game", L"\u041d\u043e\u0432\u0430\u044f \u0438\u0433\u0440\u0430"), translate(L"Return to menu", L"\u0412\u0435\u0440\u043d\u0443\u0442\u044c\u0441\u044f \u0432 \u043c\u0435\u043d\u044e") }, 2 };
	default:
		if (recentWorld > 0)
			return { L"", { translate(L"Continue", L"\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c"), translate(L"New game", L"\u041d\u043e\u0432\u0430\u044f \u0438\u0433\u0440\u0430"),
				translate(L"Settings", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438"), translate(L"Exit", L"\u0412\u044b\u0445\u043e\u0434") }, 4 };
		return { L"", { translate(L"New game", L"\u041d\u043e\u0432\u0430\u044f \u0438\u0433\u0440\u0430"),
			translate(L"Settings", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438"), translate(L"Exit", L"\u0412\u044b\u0445\u043e\u0434") }, 3 };
	}
}

void Title::handleKeyboard(sf::Keyboard::Key key)
{
	loadFailed = false;
	const int count = getMenu().count;
	switch (key)
	{
	case sf::Keyboard::Up:
	case sf::Keyboard::Numpad8:
		selected = (selected + count - 1) % count;
		playSound(SoundID::MenuMove);
		break;
	case sf::Keyboard::Down:
	case sf::Keyboard::Numpad2:
		selected = (selected + 1) % count;
		playSound(SoundID::MenuMove);
		break;
	case sf::Keyboard::Enter:
	case sf::Keyboard::Space:
		activateSelection();
		break;
	case sf::Keyboard::Escape:
		if (screen != Screen::Main)
		{
			selected = screen == Screen::Settings ? 3 : (screen == Screen::Pause ? 0 : 1);
			activateSelection();
		}
		break;
	default:
		break;
	}
}

void Title::activateSelection()
{
	playSound(SoundID::MenuSelect);
	if (screen == Screen::Settings)
	{
		switch (selected)
		{
		case 0:
			language = isRussian() ? Language::English : Language::Russian;
			if (settingsReturn == Screen::Pause)
				getWorld().updateStatus();
			break;
		case 1:
			stack->pushState(std::make_unique<Help>());
			break;
		case 2:
			if (settingsReturn == Screen::Pause)
				stack->pushState(std::make_unique<BestiaryScreen>(WorldSave::activeSlot()));
			else
				stack->pushState(std::make_unique<WorldSelect>(true));
			break;
		case 3:
			screen = settingsReturn;
			selected = screen == Screen::Main && recentWorld > 0 ? 2 : 1;
			break;
		}
		return;
	}

	const int mainOffset = recentWorld > 0 ? 1 : 0;
	if ((screen == Screen::Main && selected == 1 + mainOffset) || (screen == Screen::Pause && selected == 1))
	{
		settingsReturn = screen;
		screen = Screen::Settings;
		selected = 0;
		return;
	}

	if (screen == Screen::Pause && selected == 0)
	{
		stack->popState();
		return;
	}

	if (screen == Screen::Main)
	{
		if (selected == 2 + mainOffset)
			stack->clearStates();
		else if (selected == mainOffset)
			stack->pushState(std::make_unique<WorldSelect>());
		else
			loadFailed = !WorldSelect::openWorld(recentWorld, true);
		return;
	}

	if (stack->saveProgress())
	{
		const bool chooseWorld = screen == Screen::GameOver && selected == 0;
		stack->clearStates();
		stack->pushState(std::make_unique<Title>());
		if (chooseWorld)
			stack->pushState(std::make_unique<WorldSelect>());
	}
}

void Title::update(sf::Time)
{
	if (screen != Screen::Main || saveRevision == WorldSave::revision())
		return;

	const bool hadRecent = recentWorld > 0;
	saveRevision = WorldSave::revision();
	recentWorld = WorldSave::mostRecent();
	if (hadRecent && recentWorld == 0 && selected > 0)
		--selected;
}

bool Title::blocksUpdatesBelow() const
{
	return screen == Screen::Pause || (screen == Screen::Settings && settingsReturn == Screen::Pause);
}

bool Title::isTitleMenu() const
{
	return screen == Screen::Main || (screen == Screen::Settings && settingsReturn == Screen::Main);
}

int Title::panelTop() const
{
	return isTitleMenu() ? (getMenu().count == 4 ? 14 : 16) : (console->getSize().y - panelHeight) / 2;
}

void Title::drawBefore()
{
	if (isTitleMenu())
	{
		console->clear();
		drawArtwork(*console);
	}
}

void Title::drawAfter()
{
	const auto menu = getMenu();
	const auto size = console->getSize();
	const int left = (size.x - panelWidth) / 2;
	const int top = panelTop();
	drawRect(left, top, panelWidth, isTitleMenu() && menu.count == 3 ? 9 : panelHeight);

	const auto centered = [this, left](int y, const std::wstring& text, const sf::Color& color)
	{
		console->setString(left + (panelWidth - static_cast<int>(text.size())) / 2, y, text, color);
	};
	if (loadFailed)
		centered(top, translate(L" Could not load save ", L" \u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0437\u0430\u0433\u0440\u0443\u0437\u0438\u0442\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 "), sf::Color(255, 125, 105));
	else if (*menu.heading)
		centered(top, L" " + std::wstring(menu.heading) + L" ",
		screen == Screen::GameOver ? sf::Color(255, 125, 105) : sf::Color(148, 224, 200));

	for (int i = 0; i < menu.count; ++i)
	{
		const int y = top + firstOptionOffset + i * optionSpacing;
		const std::wstring label = menu.options[i];
		if (i == selected)
		{
			console->setColor(left + 2, y, panelWidth - 4, 1, sf::Color(35, 64, 60));
			centered(y, L"> " + label + L" <", sf::Color(172, 255, 217));
		}
		else
			centered(y, label, sf::Color::White);
	}
}
