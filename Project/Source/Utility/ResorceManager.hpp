#pragma once

#include <SFML/Graphics/Font.hpp>

#include <unordered_map>
#include <memory>

enum class FontID {
	Console,
	UI
};

class ResourceManager {
public:
	void loadFont(FontID id, const std::string& filename);
	sf::Font& getFont(FontID id);

private:
	std::unordered_map<FontID, std::unique_ptr<sf::Font>> fonts;


};

