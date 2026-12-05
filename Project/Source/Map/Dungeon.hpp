#pragma once

#include "MapGenerator.hpp"
#include <array>

class Dungeon : public MapGenerator
{
	friend class WorldSave;
public:
	static constexpr int figureCount = 6;
	static constexpr int figureRows = 4;
	static constexpr int rowsPerGuide = figureRows / 2;
	struct Figure
	{
		std::array<int, figureRows> rooms;
	};
	static float guideAxis(int type, float heightFraction);
	static float spineHeight(int type, float widthFraction, int direction);
	static sf::Vector2f zigVertex(int index, int direction);

private:
	void onGenerate() override;

	sf::Vector2i findFloor(const Room& room);

	void addTreasures(const Room& room);

	bool generateLayout(bool milestone, int figure, int secondary, int roomCount, int turnedGuide);
	bool placeStairPassage(const Room& room);
	int entryRoom = 0;
	void placeHarmlessSnake();
	void placeItems();
	void placeTraps();
	int noFood = 0;
	bool legacyLayout = false;
	bool compactCorridors = true;
	bool linkedCorridors = true;
	bool corridorFeatures = true;
	bool rotateGuides = true;
};
