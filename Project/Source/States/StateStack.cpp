#include "StateStack.hpp"
#include "Play.hpp"
#include <algorithm>

void StateStack::handleEvent(const sf::Event& event)
{
	// for (auto it = stack.rbegin(); it != stack.rend(); ++it)
		// (*it)->handleEvent(event);

	if (event.type == sf::Event::KeyPressed && !stack.empty())
	{
		if (event.key.code == sf::Keyboard::T && event.key.control && event.key.shift)
		{
			const auto developer = std::find_if(stack.rbegin(), stack.rend(), [](const auto& state)
				{ return state->isDeveloperScreen(); });
			if (developer != stack.rend())
			{
				for (auto it = stack.rbegin(); it != developer; ++it)
					popState();
				(*developer)->toggleDeveloperScreen();
			}
			else
			{
				const auto play = std::find_if(stack.rbegin(), stack.rend(), [](const auto& state)
					{ return dynamic_cast<Play*>(state.get()) != nullptr; });
				if (play == stack.rend())
					Play::openDeveloperScreen(false, false);
				else
					static_cast<Play*>(play->get())->toggleDeveloperScreen();
			}
		}
		else
			stack.back()->handleKeyboard(event.key.code);
	}

	applyPendingChanges();
}

void StateStack::update(sf::Time dt)
{
	for (auto it = stack.rbegin(); it != stack.rend(); ++it)
	{
		(*it)->update(dt);
		if ((*it)->blocksUpdatesBelow())
			break;
	}

	applyPendingChanges();
}

void StateStack::drawBefore()
{
	for (auto& state : stack)
		state->drawBefore();
}

void StateStack::drawScene(sf::RenderTarget& target)
{
	for (auto& state : stack)
		state->drawScene(target);
}

void StateStack::drawOverlay(sf::RenderTarget& target)
{
	if (!stack.empty())
		stack.back()->drawOverlay(target);
}

void StateStack::drawAfter()
{
	for (auto& state : stack)
		state->drawAfter();
}

void StateStack::pushState(State::Ptr state)
{
	pendingList.emplace_back(Action::Push, std::move(state));
}

void StateStack::popState()
{
	pendingList.emplace_back(Action::Pop, nullptr);
}

void StateStack::clearStates()
{
	pendingList.emplace_back(Action::Clear, nullptr);
}

bool StateStack::isEmpty() const
{
	return stack.empty();
}

bool StateStack::isRebinding() const
{
	return !stack.empty() && stack.back()->isRebinding();
}

bool StateStack::canSaveProgress() const
{
	for (const auto& state : stack)
		if (!state->canSaveProgress())
			return false;
	return true;
}

bool StateStack::saveProgress()
{
	if (!canSaveProgress())
		return false;
	for (auto& state : stack)
		if (!state->saveProgress())
			return false;
	return true;
}

void StateStack::applyPendingChanges()
{
	for (auto& change : pendingList)
	{
		switch (change.first)
		{
		case Action::Push:
			stack.emplace_back(std::move(change.second));
			break;

		case Action::Pop:
			stack.pop_back();
			break;

		case Action::Clear:
			stack.clear();
			break;
		}
	}

	pendingList.clear();
}
