#pragma once

#include "MapGenerator.hpp"

class Dungeon : public MapGenerator
{
	friend class WorldSave;
private:
	void onGenerate() override;

	sf::Vector2i findFloor(const Room& room);

	void addTreasures(const Room& room);

	void generateLayout(const Room& startRoom, const Room& centerRoom);
	bool placeStairPassage(const Room& room);
	bool placeSecretRooms();
	void placeItems();
	void placeTraps();
	int noFood = 0;
};
