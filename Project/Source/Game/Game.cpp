#include "Game.hpp"
#include "Controls.hpp"
#include "../Utility/Language.hpp"
#include "../States/Title.hpp"
#include "../Utility/WindowsHelper.hpp"
#include "../Graphics/Tiles.hpp"

#include <SFML/Window/Event.hpp>

#include <algorithm> // max
#include <iostream>

namespace
{
	const std::wstring title = L"Boomgue";
	const sf::Vector2i mapSize(80, 25);

	const sf::Vector2i statusSize(16, 7);
	const sf::Vector2i logSize(mapSize.x - statusSize.x - Status::EffectsWidth - 2, statusSize.y);

	const int bottomMargin = 5;

}

Game::Game()
	: bloomEffect(resources)
{
	loadLanguage();
	loadTilesSetting();
	loadResources();
	brickSound.setBuffer(resources.getSound(SoundID::Tick));
	brickSound.setVolume(22.f);
	brickSound.setPitch(1.65f);

	console = std::make_unique<Console>(mapSize.x, mapSize.y, resources.getFont(FontID::Console), 20);
	console->setTileset(resources.getTexture(TextureID::Tiles));
	sf::Vector2i size = console->getSize();
	sf::Vector2f tileSize = console->getTileSize();

	status = std::make_unique<Status>(statusSize.x, statusSize.y, resources.getFont(FontID::UI), 20, tileSize);
	console->setPosition(0.f, Status::TopInset);
	const float hudTop = size.y * tileSize.y + Status::TopInset;
	status->setPosition(0.f, hudTop);

	log = std::make_unique<MessageLog>(logSize.x, logSize.y, resources.getFont(FontID::UI), 20, tileSize);
	log->setPosition((statusSize.x + 1) * tileSize.x, hudTop);

	size.y += std::max(statusSize.y, logSize.y);

	unsigned int width = static_cast<unsigned int>(size.x * tileSize.x);
	unsigned int height = static_cast<unsigned int>(size.y * tileSize.y) + bottomMargin + Status::TopInset;
	std::cout << "Window Size: " << width << " x " << height << '\n';

	sceneSize = { width, height };
	initializeWindow(sf::VideoMode(width, height), sf::Style::Close);

	renderTexture.create(width, height);

	GameObject::setStatus(*status);
	GameObject::setLog(*log);
	GameObject::setResources(resources);
	GameObject::setStack(stack);

	State::initialize(stack, *console);
	stack.pushState(std::make_unique<Title>());
}

void Game::run()
{
	static const sf::Time timePerFrame = sf::seconds(1.f / 60.f);

	sf::Clock clock;
	sf::Time timeSinceLastUpdate;

	while (window.isOpen())
	{
		sf::Time dt = clock.restart();
		timeSinceLastUpdate += dt;

		if (timeSinceLastUpdate >= timePerFrame)
		{
			timeSinceLastUpdate -= timePerFrame;

			processInput();
			update(timePerFrame);
		}

#ifdef _DEBUG
		// FPS Counter
		static sf::Time elapsedTime;
		static std::size_t numFrames = 0;

		elapsedTime += dt;
		numFrames += 1;

		if (elapsedTime >= sf::seconds(1.f))
		{
			window.setTitle("FPS: " + std::to_string(numFrames));
			elapsedTime -= sf::seconds(1.f);
			numFrames = 0;
		}
#endif

		if (window.isOpen())
			render();
	}
}

void Game::processInput()
{
	sf::Event event;

	while (window.pollEvent(event))
	{
		if (event.type == sf::Event::LostFocus)
		{
			escapeDown = false;
			inventoryHeldKey = sf::Keyboard::Unknown;
		}
		else if (event.type == sf::Event::KeyPressed || event.type == sf::Event::KeyReleased)
		{
			if (event.type == sf::Event::KeyReleased && inventoryHeldKey == event.key.code)
				inventoryHeldKey = sf::Keyboard::Unknown;
			else if (event.type == sf::Event::KeyPressed && !stack.isRebinding()
				&& Controls::canonical(event.key.code) == sf::Keyboard::E)
			{
				if (inventoryHeldKey == event.key.code)
					continue;
				inventoryHeldKey = event.key.code;
			}

			bool* held = nullptr;
			if (event.key.code == sf::Keyboard::Escape)
				held = &escapeDown;


			if (held)
			{
				const bool pressed = event.type == sf::Event::KeyPressed;
				if (pressed && *held)
					continue;
				*held = pressed;
			}
		}

		if (event.type == sf::Event::Closed)
			closeRequested = true;

		else if (event.type == sf::Event::Resized)
			window.setView(fitGameView(sceneSize, { event.size.width, event.size.height }));

		else if (!closeRequested && !stack.isRebinding() && event.type == sf::Event::KeyReleased && event.key.code == sf::Keyboard::F11)
			toggleFullscreen();

		else if (!closeRequested && event.type == sf::Event::KeyPressed)
		{
			switch (event.key.code)
			{
			case sf::Keyboard::F9:
				if (!stack.isRebinding())
					postEffect = !postEffect;
				break;
			
			}
			stack.handleEvent(event);
		}

	}
}

void Game::update(sf::Time dt)
{
	if (status->update(dt))
		brickSound.play();
	stack.update(dt);
	if (stack.isEmpty())
		window.close();
	else if (closeRequested && stack.canSaveProgress())
	{
		closeRequested = false;
		if (stack.saveProgress())
			window.close();
	}
}

void Game::render()
{
	// TODO: Reduce draw calls (Console)

	window.clear();

	stack.drawBefore();

	if (postEffect && PostEffect::isSupported())
	{
		renderTexture.clear();
		renderTexture.draw(*console);
		renderTexture.display();
		bloomEffect.apply(renderTexture, window);
	}

	stack.drawAfter();

	window.draw(*console);
	window.draw(*status);
	window.draw(*log);
	status->drawDamageEdges(window);
	status->drawExperience(window);
	stack.drawOverlay(window);

	window.display();
}

void Game::loadResources()
{
	resources.loadFont(FontID::Console, "Fonts/VT220-mod.ttf");
	resources.loadFont(FontID::UI, "Fonts/VT220-mod.ttf");

	resources.loadTexture(TextureID::Tiles, "Images/tiles.png");

	// Sound effects from Donnie Russell's Tile Rogue
	resources.loadSound(SoundID::Armor, "Sound/armor.wav");
	resources.loadSound(SoundID::Bell, "Sound/bell.wav");
	resources.loadSound(SoundID::MenuMove, "Sound/menu-move.wav");
	resources.loadSound(SoundID::MenuSelect, "Sound/menu-select.wav");
	resources.loadSound(SoundID::StatsOpen, "Sound/stats-open.wav");
	resources.loadSound(SoundID::BombSmall, "Sound/bomb-small.wav");
	resources.loadSound(SoundID::BombLarge, "Sound/bomb-large.wav");
	resources.loadSound(SoundID::Confusion, "Sound/confusion.wav");
	resources.loadSound(SoundID::Eat, "Sound/eat.wav");
	resources.loadSound(SoundID::Experience, "Sound/experience.wav");
	resources.loadSound(SoundID::Fire, "Sound/fire.wav");
	resources.loadSound(SoundID::Found, "Sound/found.wav");
	resources.loadSound(SoundID::Gold, "Sound/gold.wav");
	resources.loadSound(SoundID::Ice, "Sound/ice.wav");
	resources.loadSound(SoundID::MonsterDie, "Sound/monsterdie.wav");
	resources.loadSound(SoundID::MonsterHit, "Sound/monsterhit.wav");
	resources.loadSound(SoundID::MonsterMiss, "Sound/monstermiss.wav");
	resources.loadSound(SoundID::HeroDeath, "Sound/hero-death.wav");
	resources.loadSound(SoundID::RogueHit, "Sound/roguehit.wav");
	resources.loadSound(SoundID::RogueMiss, "Sound/roguemiss.wav");
	resources.loadSound(SoundID::Stairs, "Sound/stairs.wav");
	resources.loadSound(SoundID::NewDepth, "Sound/new-depth.wav");
	resources.loadSound(SoundID::Teleport, "Sound/teleport.wav");
	resources.loadSound(SoundID::Tick, "Sound/tick.wav");
	resources.loadSound(SoundID::Trap, "Sound/trap.wav");
	resources.loadSound(SoundID::Win, "Sound/win.wav");
	resources.loadSound(SoundID::Zap, "Sound/zap.wav");
}

void Game::initializeWindow(sf::VideoMode mode, sf::Uint32 style)
{
	window.create(mode, title, style);
	if (!window.isOpen())
		return;

	if (!(style & sf::Style::Fullscreen))
		centerWindow(window.getSystemHandle());
	window.setView(fitGameView(sceneSize, window.getSize()));
}

void Game::toggleFullscreen()
{
	if (!fullscreen)
	{
		initializeWindow(sf::VideoMode::getDesktopMode(), sf::Style::Fullscreen);
		fullscreen = window.isOpen();
		if (fullscreen)
			return;
	}

	fullscreen = false;
	initializeWindow(sf::VideoMode(sceneSize.x, sceneSize.y), sf::Style::Close);
}
