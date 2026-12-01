#pragma once

#include "MapGenerator.hpp"

class Dungeon : public MapGenerator
{
	friend class WorldSave;
private:
	void onGenerate() override;

	sf::Vector2i findFloor(const Room& room);

	void addTreasures(const Room& room);

	void placeSecretRoom();
	void placeItems();
	void placeTraps();
	int noFood = 0;
};
