#include "StateStack.hpp"

void StateStack::handleEvent(const sf::Event& event)
{
	if (const auto* keyPressed = event.getIf<sf::Event::KeyPressed>())
	{
		if (!stack.empty())
			stack.back()->handleKeyboard(keyPressed->code);
	}

	applyPendingChanges();
}

void StateStack::update(sf::Time dt)
{
	for (auto it = stack.rbegin(); it != stack.rend(); ++it)
		(*it)->update(dt);

	applyPendingChanges();
}

void StateStack::draw()
{
	// from bottom to top, so windows (Help) are drawn over the game
	for (auto& state : stack)
		state->draw();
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
			if (!stack.empty())
				stack.pop_back();
			break;

		case Action::Clear:
			stack.clear();
			break;
		}
	}

	pendingList.clear();
}
