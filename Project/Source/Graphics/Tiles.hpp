#pragma once

// Map textures (Images/tiles.png) can be turned off in settings,
// then the map is drawn with font symbols like before.
inline bool tilesEnabled = true;

void loadTilesSetting();
void toggleTiles();
