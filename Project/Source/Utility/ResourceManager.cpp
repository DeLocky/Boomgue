#include "ResorceManager.hpp"




void ResourceManager::loadFont(FontID id, const std::string& filename)
{
	auto font = std::make_unique<sf::Font>();

	if (!font->openFromFile(filename))
		throw std::runtime_error("ResourceManager::loadFont - Failed to load " + filename);

	fonts[id] = std::move(font);
}

sf::Font& ResourceManager::getFont(FontID id)
{
	auto found = fonts.find(id);
	assert(found != fonts.end());

	return *found->second;
}