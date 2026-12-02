#include "Tiles.hpp"
#include "../Game/WorldSave.hpp"

#include <fstream>
#include <string>

void loadTilesSetting()
{
	std::ifstream input(WorldSave::dataPath("tiles.txt"));
	std::string value;
	input >> value;
	tilesEnabled = value != "off"; // on by default
}

void toggleTiles()
{
	tilesEnabled = !tilesEnabled;
	std::ofstream output(WorldSave::dataPath("tiles.txt"));
	output << (tilesEnabled ? "on" : "off") << '\n';
}
