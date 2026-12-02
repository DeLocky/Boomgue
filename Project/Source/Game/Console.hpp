#pragma once

#include <SFML/Graphics/Drawable.hpp>
#include <SFML/Graphics/Transformable.hpp>
#include <SFML/Graphics/Vertex.hpp>

#include <vector>
#include <array>
#include <string>
#include <map>

namespace sf
{
	class Font;
	class Glyph;
	class Texture;

}



class Console : public sf::Drawable, public sf::Transformable
{
public:
	enum Layer
	{
		Background,
		Ground, // floor, walls, doors (sprites)
		TextLayer,
		Sprites, // player, items, traps
		Foreground,
		LayerCount
	};

public:
	Console(int width, int height, const sf::Font& font, int fontSize);

	void clear();
	void clear(Layer layer);

	// Characters from the tileset are drawn as pictures instead of font glyphs
	void setTileset(const sf::Texture& texture);

	void setChar(int x, int y, wchar_t ch, const sf::Color& color = sf::Color::White);
	void setString(int x, int y, const std::wstring& str, const sf::Color& color = sf::Color::White);

	void setColor(int x, int y, const sf::Color& color, Layer layer = Background);
	void setColor(int left, int top, int width, int height, const sf::Color& color, Layer layer = Background);

	void brightenChar(int x, int y, float amount);
	void setColorA(int x, int y, sf::Uint8 alpha); // used for FOV

	const sf::Vector2i& getSize() const;
	const sf::Vector2f& getTileSize() const;

private:
	enum CellTop
	{
		NoTop,
		TopGlyph,
		TopSprite
	};

	bool isInBounds(int x, int y) const;

	void setGlyph(int x, int y, wchar_t ch, const sf::Color& color);
	void setSprite(int x, int y, Layer layer, int index, const sf::Color& color);
	void clearGround(int x, int y);
	void hideQuad(int x, int y, Layer layer);

	sf::Uint8 getAlpha(int x, int y, Layer layer) const;
	void setAlpha(int x, int y, Layer layer, sf::Uint8 alpha);

	void draw(sf::RenderTarget& target, sf::RenderStates states) const override;

private:
	const sf::Font& font;
	const sf::Texture& texture;
	const int fontSize;

	sf::Vector2i size;
	sf::Vector2f tileSize;
	sf::Vector2f origin;

	std::array<std::vector<sf::Vertex>, LayerCount> layers;
	std::array<const sf::Glyph*, 95> ascii;

	const sf::Texture* tileset = nullptr;
	std::map<wchar_t, int> sprites; // char -> index in tiles.png
	int groundCount = 0; // first sprites in tiles.png are ground tiles

	std::vector<bool> hasGround;
	std::vector<CellTop> top;
};
