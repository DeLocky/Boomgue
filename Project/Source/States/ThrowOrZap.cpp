#include "ThrowOrZap.hpp"
#include "../Game/Controls.hpp"
#include "../Game/Bestiary.hpp"
#include "../Utility/Language.hpp"
#include "StateStack.hpp"
#include "../World/World.hpp"
#include "../Game/Console.hpp"
#include "../Utility/Utility.hpp"

#include <algorithm>

namespace
{
	const sf::Time secondsPerTick = sf::seconds(0.05f);
	const sf::Time blastSpread = sf::milliseconds(70);
	const sf::Time blastDuration = sf::milliseconds(230);

	bool admitsBlast(const Level& level, sf::Vector2i cell)
	{
		return level.isInBounds(cell) && level.at(cell).passable && level.at(cell).type != Tile::Door;
	}
}

ThrowOrZap::ThrowOrZap(Callback callback)
	: callback(std::move(callback))
{
}

ThrowOrZap::ThrowOrZap(std::unique_ptr<Item> object, Direction dir)
	: object(std::move(object))
	, dir(dir)
	, elapsedTime(secondsPerTick)
{
}

void ThrowOrZap::handleKeyboard(sf::Keyboard::Key key)
{
	key = Controls::canonical(key);
	if (object || !blast.empty())
		return;

	// TODO: Player class���� Ű ���ε��� �����Ͽ� ����� ��

	dir = Direction::None;

	switch (key)
	{
	case sf::Keyboard::Escape:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
		getLog().popBack();
		stack->popState();
		break;

	case sf::Keyboard::Left:
	case sf::Keyboard::Numpad4:
	case sf::Keyboard::H:
		dir = Direction::W;
		break;

	case sf::Keyboard::Right:
	case sf::Keyboard::Numpad6:
	case sf::Keyboard::L:
		dir = Direction::E;
		break;

	case sf::Keyboard::Up:
	case sf::Keyboard::Numpad8:
	case sf::Keyboard::K:
		dir = Direction::N;
		break;

	case sf::Keyboard::Down:
	case sf::Keyboard::Numpad2:
	case sf::Keyboard::J:
		dir = Direction::S;
		break;

	case sf::Keyboard::Home:
	case sf::Keyboard::Numpad7:
	case sf::Keyboard::Y:
		dir = Direction::NW;
		break;

	case sf::Keyboard::End:
	case sf::Keyboard::Numpad1:
		dir = Direction::SW;
		break;

	case sf::Keyboard::PageUp:
	case sf::Keyboard::Numpad9:
	case sf::Keyboard::U:
		dir = Direction::NE;
		break;

	case sf::Keyboard::PageDown:
	case sf::Keyboard::Numpad3:
	case sf::Keyboard::N:
		dir = Direction::SE;
		break;
	}

	if (dir != Direction::None)
	{
		getLog().popBack();

		object = std::move(callback(dir));

		if (!object)
		{
			stack->popState();
			getWorld().endPlayerTurn();
		}

		else
			elapsedTime = secondsPerTick;
	}
}

#include "../World/ActorPlayer.hpp"
#include "../World/Items/Weapon.hpp"
#include "../Action/AttackAction.hpp"


void ThrowOrZap::startBlast(sf::Vector2i center)
{
	auto& level = getLevel();
	bool openedRoom = false;
	for (const auto& direction : Direction::Cardinal)
		openedRoom = level.openSecretRoom(center + sf::Vector2i(direction.x, direction.y)) || openedRoom;
	if (openedRoom)
	{
		getWorld().reloadFov();
		getWorld().computeFov();
		message(L"A secret passage opens!", sf::Color(255, 215, 115));
	}

	const auto room = level.roomAt(center);
	const auto& player = getWorld().getPlayerActor();
	if (room.width == 0 && !player.hasFlag(Actor::IsBlind))
		level.lightCorridor(center);
	else if (!player.hasFlag(Actor::IsBlind) && (room.contains(player.getPosition()) || level.at(center).visible))
		level.illuminateRoom(room);
	smallBlast = object->isSmallBomb();
	blast.push_back(center);
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
		{
			if ((dx == 0 && dy == 0) || (smallBlast && dx != 0 && dy != 0))
				continue;

			const auto cell = center + sf::Vector2i(dx, dy);
			if (!admitsBlast(level, cell))
				continue;

			// A diagonal cell must have an open path around the corner.
			if (dx != 0 && dy != 0 && !admitsBlast(level, center + sf::Vector2i(dx, 0))
				&& !admitsBlast(level, center + sf::Vector2i(0, dy)))
				continue;

			blast.push_back(cell);
		}

	object.reset();
	elapsedTime = sf::Time::Zero;
	playSound(smallBlast ? SoundID::BombSmall : SoundID::BombLarge);
	message(L"The bomb explodes!", sf::Color(255, 169, 65));
}

void ThrowOrZap::finishBlast()
{
	auto& world = getWorld();
	auto& player = world.getPlayerActor();
	std::vector<Actor*> defeated;
	for (const auto& cell : blast)
	{
		auto* target = getLevel().actorAt(cell);
		if (!target || target->isDead() || target->evadePlayerAttack())
			continue;

		const int damage = world.testPlayerDamage(cell == blast.front() ? rollDice(smallBlast ? 2 : 3, 4)
			: (smallBlast ? 1 : rollDice(1, 4)));
		target->takeDamage(damage);
		message(L"Blast damage to {0}: {1}.", { *target, std::to_wstring(damage) });
		if (target->isDead())
			defeated.push_back(target);
		else if (target != &player)
			target->startRun();
	}
	for (auto* target : defeated)
	{
		if (target == &player || !player.isDead())
			player.killed(*target);
		else
			Bestiary::defeat(target->getChar());
	}

	stack->popState();
	world.endPlayerTurn();
}

void ThrowOrZap::update(sf::Time dt)
{
	if (!blast.empty())
	{
		elapsedTime += dt;
		if (elapsedTime >= blastDuration)
			finishBlast();
		return;
	}

	if (!object)
		return;

	elapsedTime += dt;

	if (elapsedTime < secondsPerTick)
		return;

	elapsedTime -= secondsPerTick;

	Level& level = getLevel();
	if (object->isBomb())
	{
		const auto position = object->getPosition();
		const auto next = position + sf::Vector2i(dir.x, dir.y);
		if (!admitsBlast(level, next))
			startBlast(position);
		else
		{
			object->move(dir);
			spark = !spark;
			if (level.actorAt(next))
				startBlast(next);
		}
		return;
	}

	object->move(dir);

	sf::Vector2i pos = object->getPosition();

	// if (!level.at(pos).passable || level.at(pos).type == Tile::Door)
	if (!level.at(pos).isGround())
	{
		if (object->isSame(ItemType::Weapon, Weapon::Flame))
			message(L"{0} vanishes with a puff of smoke.", { *object });
		
		else
		{
			// UNDONE: fall: fallpos:

			std::vector<Direction> dirs;

			dir = -dir;
			auto left = dir.left45();
			auto right = dir.right45();

			// TODO: ���� group�� �������� ��ħ (epyx rogue)
			
			if (!level.actorAt(pos + dir) && !level.itemAt(pos + dir))
				dirs.emplace_back(dir);

			if (level.at(pos + left).isGround() && !level.itemAt(pos + left))
				dirs.emplace_back(left);

			if (level.at(pos + right).isGround() && !level.itemAt(pos + right))
				dirs.emplace_back(right);

			if (!dirs.empty())
			{
				pos += dirs[randomInt(dirs.size())];
				object->setPosition(pos);
				level.attach(std::move(object));
			}

			else
			{
				Word theName(std::wstring(translate(L"the ", L"")) + object->getName(), object->getColor());
				message(L"{0} vanishes as it hits the ground.", { theName });
			}
		}

		stack->popState();
		getWorld().endPlayerTurn();
	}

	// TODO: ���� �� ���� �ִ� ���?

	else
	{
		Actor* actor = level.actorAt(pos);

		if (actor)
		{
			if (object->isSame(ItemType::Weapon, Weapon::Flame))
			{
				const bool evaded = actor->evadePlayerAttack();
				if (!evaded && (actor->hasFlag(Actor::IsHarmlessSnake) || !actor->throwCheck(Actor::Magic)))
				{
					actor->takeDamage(getWorld().testPlayerDamage(rollDice(6, 6)));
					if (actor->getType() != Actor::Hero)
						actor->startRun();

					// TODO: AttackAction�� �Լ��� ����ؼ� ����, ����ġ ȹ�� ��
					// hit_monster() > fight()
					message(L"{0} hits {1}.", { *object, *actor });

					if (actor->isDead())
					{
						if (actor->getType() == Actor::Enemy)
							Bestiary::defeat(actor->getChar());
						message(L"{0} killed {1}.", { *object, *actor });
					}
				}

				else if (!evaded)
				{
					if (actor->getType() != Actor::Hero)
						actor->startRun();

					message(L"{0} whizzes past {1}.", { *object, *actor });
				}
			}

			else
			{
				// TODO: ȥ�� ���¿��� ��ô, ������ �ֵθ��� ���� ó���� ��� �� ������

				std::make_unique<AttackAction>(*actor, dir, object.get())->perform(getWorld().getPlayerActor());

				if (object->getCount() >= 1)
				{
					// UNDONE: fall: fallpos:

					std::vector<Direction> dirs;

					for (int dy = -1; dy <= 1; ++dy)
						for (int dx = -1; dx <= 1; ++dx)
						{
							Direction dir(dx, dy);

							if (level.at(pos + dir).isGround() && !level.itemAt(pos + dir))
								dirs.emplace_back(dir);
						}

					if (!dirs.empty())
					{
						pos += dirs[randomInt(dirs.size())];
						object->setPosition(pos);
						level.attach(std::move(object));
					}

					else
					{
						Word theName(std::wstring(translate(L"the ", L"")) + object->getName(), object->getColor());
						message(L"{0} vanishes as it hits the ground.", { theName });
					}
				}
			}

			// TODO: ����
			stack->popState();
			getWorld().endPlayerTurn();
		}
	}
}

void ThrowOrZap::drawBefore()
{
	auto& scene = getWorld().getMapConsole();
	if (!blast.empty())
	{
		const auto count = elapsedTime < blastSpread ? 1 : blast.size();
		for (std::size_t i = 0; i < count; ++i)
		{
			const auto& cell = blast[i];
			if (getLevel().at(cell).visible)
				scene.setChar(cell.x, cell.y, L'*', i == 0 ? sf::Color(255, 239, 156) : sf::Color(255, 150, 46));
		}
	}
	if (object && getWorld().isVisible(*object))
	{
		if (object->isSmallBomb() && spark)
		{
			const auto position = object->getPosition();
			scene.setChar(position.x, position.y, L'*', sf::Color(255, 189, 71));
		}
		else
			object->draw(scene);
	}
}
