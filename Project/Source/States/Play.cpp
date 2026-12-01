#include "Play.hpp"
#include "Help.hpp"
#include "Inventory.hpp"
#include "Title.hpp"
#include "StateStack.hpp"
#include "../Game/WorldSave.hpp"
#include "../Game/Status.hpp"
#include "../Game/Controls.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../World/ActorPlayer.hpp"
#include "../Action/ItemAction.hpp"
#include "../Utility/Language.hpp"

#include <algorithm>

Play::Play(int slot, bool resume)
	: slot(slot)
	, world(*console, resume ? slot : 0)
	, visitedDepthCount(world.getVisitedDepthCount())
{
	WorldSave::setActiveSlot(slot);
	getLog().clear();
	if (!resume)
	{
		BloomEffect::hallucination = false;
		message(L"hello, {0}.  Welcome to the Dungeon of Doom.", { Word(L"adventurer", sf::Color::White) });
	}
	saveProgress();
}

bool Play::saveProgress()
{
	if (WorldSave::write(slot, world))
		return true;
	message(translate(L"Could not save this world.", L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u043c\u0438\u0440."));
	return false;
}

void Play::handleKeyboard(sf::Keyboard::Key key)
{
	key = Controls::canonical(key);
	ActorPlayer& actor = world.getPlayerActor();

	if (actor.isDead())
		return;

	actor.setRunning(false);

	if (key == sf::Keyboard::Escape)
	{
		playSound(SoundID::MenuSelect);
		saveProgress();
		stack->pushState(std::make_unique<Title>(Title::Screen::Pause));
		return;
	}

	if (actor.hasFlag(Actor::NoCommand))
		return;

	switch (key)
	{
	case sf::Keyboard::F1:
		playSound(SoundID::MenuSelect);
		stack->pushState(std::make_unique<Help>());
		break;

	case sf::Keyboard::Slash:
		if (sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::RShift))
			stack->pushState(std::make_unique<Help>());
		break;

	case sf::Keyboard::E:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
		stack->pushState(std::make_unique<Inventory>(actor));
		break;

	case sf::Keyboard::A:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Apply));
		break;

	case sf::Keyboard::D:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Drop));
		break;

	case sf::Keyboard::B:
	{
		Item* bomb = actor.thrownBomb;
		if (!bomb)
		{
			auto found = std::find_if(actor.pack.begin(), actor.pack.end(),
				[](const auto& item) { return item->isSmallBomb(); });
			if (found == actor.pack.end())
				found = std::find_if(actor.pack.begin(), actor.pack.end(),
					[](const auto& item) { return item->isBomb(); });
			if (found != actor.pack.end())
				bomb = found->get();
		}
		if (bomb)
			std::make_unique<ThrowAction>(*bomb)->perform(actor);
		else
			message(translate(L"No bombs left.", L"\u0411\u043e\u043c\u0431\u044b \u0437\u0430\u043a\u043e\u043d\u0447\u0438\u043b\u0438\u0441\u044c."));
		return;
	}

	case sf::Keyboard::F:
		if (!actor.isDead() && actor.thrownItem)
			std::make_unique<ThrowAction>(*actor.thrownItem)->perform(actor);
		// else
			// message(L"You don't have anything appropriate", Color::White);
		break;

	case sf::Keyboard::T:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Throw));
		break;
	}

	world.handleKeyboard(key);
}

void Play::update(sf::Time dt)
{
	const int pending = world.getPendingIdentification();
	if (pending >= Inventory::IdPotion && !world.getPlayerActor().isDead())
	{
		stack->pushState(std::make_unique<Inventory>(world.getPlayerActor(),
			static_cast<Inventory::Mode>(pending)));
		return;
	}

	world.update(dt);
	descentBanner = std::max(sf::Time::Zero, descentBanner - dt);
	const auto count = world.getVisitedDepthCount();
	if (count > visitedDepthCount)
	{
		bannerDepth = world.getDepth();
		descentBanner = sf::seconds(2.2f);
	}
	visitedDepthCount = count;
	if (world.getDepth() != bannerDepth)
		descentBanner = sf::Time::Zero;
	if (!gameOverShown && world.getPlayerActor().isDead())
	{
		gameOverShown = true;
		playSound(SoundID::HeroDeath);
		saveProgress();
		stack->pushState(std::make_unique<Title>(Title::Screen::GameOver));
	}
}

void Play::drawOverlay(sf::RenderTarget& target)
{
	if (descentBanner > sf::Time::Zero)
		getStatus().drawDescent(target, bannerDepth);
}

void Play::drawBefore()
{
	world.draw();
}
