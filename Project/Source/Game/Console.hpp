#pragma once

#include <SFML/Graphics/Drawable.hpp>
#include <SFML/Graphics/Transformable.hpp>

namespace sf {
	
	class Font;
	class Glyph;

}



class Console : public sf::Drawable, public sf::Transformable
{
public:
	enum Layer
	{
		Background,
		TextLayer,
		Foreground,
		LayerCount
	};
};