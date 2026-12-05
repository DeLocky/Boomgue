#pragma once

#include "Actor.hpp"
#include "Item.hpp"
#include "Trap.hpp"
#include "../Map/Map.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <functional>

class Rng;

class Level : public Map, public GameObject
{
	friend class WorldSave;
public:
	using Ptr = std::unique_ptr<Level>;
	sf::IntRect roomArea() const;
	static int biomeIndex(int depth);

public:
	explicit Level(Rng& rng, int width, int height);

	// TODO: Use template
	void attach(Actor::Ptr actor);
	Actor::Ptr detach(Actor& actor);

	void attach(Item::Ptr item);
	Item::Ptr detach(Item& item);

	void attach(Trap::Ptr trap);
	Trap::Ptr detach(Trap& trap);

	Actor* actorAt(const sf::Vector2i& pos) const;
	Item* itemAt(const sf::Vector2i& pos) const;
	Trap* trapAt(const sf::Vector2i& pos) const;

	void foreachActors(std::function<void(Actor&)> function);
	void foreachItems(std::function<void(Item&)> function);

	sf::Vector2i findPassableTile();
	sf::Vector2i findRandomDoor(const sf::Vector2i& pos);

	sf::IntRect roomAt(const sf::Vector2i& pos) const;
	bool isInRoom(const sf::Vector2i& pos) const;
	void applyTemporaryVisibility();
	void illuminateRoom(const sf::IntRect& room);
	void lightCorridor(sf::Vector2i origin, Direction direction = Direction::None);
	bool lightRoom(const sf::Vector2i& pos);

	void setUpStairs(const sf::Vector2i& pos);
	void setDownStairs(const sf::Vector2i& pos);

	void removeDeadActors();
	bool revealSecretEntrances();
	bool openSecretRoom(sf::Vector2i entrance);

	// Used for hallucination effect
	void colorize();
	void repaint();

	void update(sf::Time dt);
	void draw(Console& console) override;
	void debugDraw(Console& console);
	void postProcess(Console& console);

private:
	Rng& rng;
	std::vector<Actor::Ptr> actors;
	std::vector<Item::Ptr> items;
	std::vector<Trap::Ptr> traps;

	sf::Vector2i upStairs;
	sf::Vector2i downStairs;

	std::vector<sf::IntRect> rooms;
	struct SecretRoom
	{
		sf::Vector2i entrance;
		sf::Vector2i direction;
	};
	std::vector<SecretRoom> secretRooms;
	int generationGuide = -1;
	int secondaryGuide = -1;
	std::vector<sf::IntRect> generationBands;
	std::vector<sf::IntRect> generationFrames;
	int guideStyle = 0;
	int turnedGuide = 0; // 0 for no turn, 1 or 2 for the guide turned clockwise.
	bool placeSecretRoom(sf::Vector2i entrance, sf::Vector2i direction);

	std::vector<sf::Vector2i> litCorridor;
	sf::Time corridorLightTime;
	sf::Time secretSightTime;
	sf::Time elapsedTime;
	bool hallucinate = false;

	// REMOVE:
	friend class World;
	friend class Dungeon;
};
