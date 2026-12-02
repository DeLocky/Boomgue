#include "Console.hpp"
#include "../Graphics/Tiles.hpp"

#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <cmath> // floor
#include <algorithm> // for_each
#include <iostream>

namespace
{
	// Size of one picture in Images/tiles.png
	const int spriteWidth = 10;
	const int spriteHeight = 20;
}

Console::Console(int width, int height, const sf::Font& font, int fontSize)
	: font(font)
	, texture(font.getTexture(fontSize))
	, fontSize(fontSize)
	, size(width, height)
	, hasGround(width * height, false)
	, top(width * height, NoTop)
{
	const_cast<sf::Texture&>(texture).setSmooth(false);

	tileSize.x = font.getGlyph(L'A', fontSize, false).advance;
	tileSize.y = font.getLineSpacing(fontSize);
	std::cout << "Console TileSize: " << tileSize.x << " x " << tileSize.y << '\n';

	sf::FloatRect bounds = sf::Text(L'A', font, fontSize).getLocalBounds();
	float topSpace = bounds.top;
	float bottomSpace = tileSize.y - (bounds.top + bounds.height);
	origin.y = std::floor((topSpace - bottomSpace) / 2.f);
	std::cout << "Console Origin: " << origin.x << ", " << origin.y << '\n';

	// HACK: for VT220-mod.ttf
	tileSize.y += 1;
	origin.y += 1;
	//

	for (auto& layer : layers)
	{
		layer.resize(width * height * 4);

		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
			{
				sf::Vertex* quad = &layer[(x + y * width) * 4];

				quad[0] = sf::Vertex(sf::Vector2f((x + 0) * tileSize.x, (y + 0) * tileSize.y), sf::Color::Transparent);
				quad[1] = sf::Vertex(sf::Vector2f((x + 1) * tileSize.x, (y + 0) * tileSize.y), sf::Color::Transparent);
				quad[2] = sf::Vertex(sf::Vector2f((x + 1) * tileSize.x, (y + 1) * tileSize.y), sf::Color::Transparent);
				quad[3] = sf::Vertex(sf::Vector2f((x + 0) * tileSize.x, (y + 1) * tileSize.y), sf::Color::Transparent);
			}
	}

	// Preload ascii glyphs from ' ' to '~'
	for (std::size_t i = 0; i < ascii.size(); ++i)
		ascii[i] = &font.getGlyph(i + 32, fontSize, false);
}

void Console::clear()
{
	for (int i = 0; i < LayerCount; ++i)
		clear(static_cast<Layer>(i));
}

void Console::clear(Layer layer)
{
	std::for_each(layers[layer].begin(), layers[layer].end(), [] (auto& v) { v.color.a = 0; });

	if (layer == Ground)
		std::fill(hasGround.begin(), hasGround.end(), false);
	else if (layer == TextLayer || layer == Sprites)
		std::fill(top.begin(), top.end(), NoTop);
}

void Console::setTileset(const sf::Texture& texture)
{
	tileset = &texture;

	// Order is the same as in tiles.png
	const std::wstring ground = { L'#', 0x00b7, L',', L'+', 0x00ab, 0x00bb };
	const std::wstring things = { L'@', L'^', L'!', L'%', L')', L'[', L'=', L'"', L'&', L'o' };

	sprites.clear();
	for (wchar_t ch : ground + things)
		sprites[ch] = static_cast<int>(sprites.size());

	groundCount = static_cast<int>(ground.size());
}

void Console::setChar(int x, int y, wchar_t ch, const sf::Color& color)
{
	if (!isInBounds(x, y))
		return;

	const int cell = x + y * size.x;
	auto found = sprites.find(ch);

	if (tileset && tilesEnabled && found != sprites.end())
	{
		if (found->second < groundCount)
		{
			// Map tile: replaces everything in the cell
			setSprite(x, y, Ground, found->second, color);
			hideQuad(x, y, TextLayer);
			hideQuad(x, y, Sprites);
			hasGround[cell] = true;
			top[cell] = NoTop;
		}
		else
		{
			// Player or item: drawn on top of the floor
			setSprite(x, y, Sprites, found->second, color);
			hideQuad(x, y, TextLayer);
			top[cell] = TopSprite;
		}
		return;
	}

	// Space clears the cell completely (used by windows)
	if (ch == L' ')
		clearGround(x, y);

	// Monster letters are drawn on top of the floor
	setGlyph(x, y, ch, color);
}

void Console::setGlyph(int x, int y, wchar_t ch, const sf::Color& color)
{
	if (!isInBounds(x, y))
		return;

	const sf::Glyph* glyph = nullptr;

	if (ch >= 32 && ch < 127)
		glyph = ascii[ch - 32];
	else
		glyph = &font.getGlyph(ch, fontSize, false);

	float x1 = glyph->bounds.left;
	float y1 = glyph->bounds.top + fontSize - origin.y;
	float x2 = glyph->bounds.left + glyph->bounds.width;
	float y2 = glyph->bounds.top + glyph->bounds.height + fontSize - origin.y;

	float u1 = static_cast<float>(glyph->textureRect.left);
	float v1 = static_cast<float>(glyph->textureRect.top);
	float u2 = static_cast<float>(glyph->textureRect.left + glyph->textureRect.width);
	float v2 = static_cast<float>(glyph->textureRect.top + glyph->textureRect.height);

	sf::Vertex* quad = &layers[TextLayer][(x + y * size.x) * 4];

	quad[0] = sf::Vertex(sf::Vector2f(x * tileSize.x + x1, y * tileSize.y + y1), color, sf::Vector2f(u1, v1));
	quad[1] = sf::Vertex(sf::Vector2f(x * tileSize.x + x2, y * tileSize.y + y1), color, sf::Vector2f(u2, v1));
	quad[2] = sf::Vertex(sf::Vector2f(x * tileSize.x + x2, y * tileSize.y + y2), color, sf::Vector2f(u2, v2));
	quad[3] = sf::Vertex(sf::Vector2f(x * tileSize.x + x1, y * tileSize.y + y2), color, sf::Vector2f(u1, v2));

	hideQuad(x, y, Sprites);
	top[x + y * size.x] = TopGlyph;
}

void Console::setSprite(int x, int y, Layer layer, int index, const sf::Color& color)
{
	// Picture is stretched to the whole cell
	float x1 = x * tileSize.x;
	float y1 = y * tileSize.y;
	float x2 = (x + 1) * tileSize.x;
	float y2 = (y + 1) * tileSize.y;

	float u1 = static_cast<float>(index * spriteWidth);
	float v1 = 0.f;
	float u2 = static_cast<float>((index + 1) * spriteWidth);
	float v2 = static_cast<float>(spriteHeight);

	sf::Vertex* quad = &layers[layer][(x + y * size.x) * 4];

	quad[0] = sf::Vertex(sf::Vector2f(x1, y1), color, sf::Vector2f(u1, v1));
	quad[1] = sf::Vertex(sf::Vector2f(x2, y1), color, sf::Vector2f(u2, v1));
	quad[2] = sf::Vertex(sf::Vector2f(x2, y2), color, sf::Vector2f(u2, v2));
	quad[3] = sf::Vertex(sf::Vector2f(x1, y2), color, sf::Vector2f(u1, v2));
}

void Console::clearGround(int x, int y)
{
	if (!isInBounds(x, y))
		return;

	hideQuad(x, y, Ground);
	hasGround[x + y * size.x] = false;
}

void Console::hideQuad(int x, int y, Layer layer)
{
	setAlpha(x, y, layer, 0);
}

sf::Uint8 Console::getAlpha(int x, int y, Layer layer) const
{
	return layers[layer][(x + y * size.x) * 4].color.a;
}

void Console::setAlpha(int x, int y, Layer layer, sf::Uint8 alpha)
{
	sf::Vertex* quad = &layers[layer][(x + y * size.x) * 4];

	quad[0].color.a = alpha;
	quad[1].color.a = alpha;
	quad[2].color.a = alpha;
	quad[3].color.a = alpha;
}

void Console::setString(int x, int y, const std::wstring& str, const sf::Color& color)
{
	int dx = 0;
	int dy = 0;

	for (wchar_t ch : str)
	{
		if (ch == L'\t')
		{
			for (int i = 0; i < 4; ++i)
				setChar(x + dx++, y + dy, L' ', color);
		}

		else if (ch == L'\n')
		{
			dx = 0;
			dy += 1;
		}

		else
		{
			// Text is always drawn with the font, even '#' or '@'
			clearGround(x + dx, y + dy);
			setGlyph(x + dx++, y + dy, ch, color);
		}
	}
}

void Console::setColor(int x, int y, const sf::Color& color, Layer layer)
{
	if (!isInBounds(x, y))
		return;

	sf::Vertex* quad = &layers[layer][(x + y * size.x) * 4];

	quad[0].color = color;
	quad[1].color = color;
	quad[2].color = color;
	quad[3].color = color;
}

void Console::setColor(int left, int top, int width, int height, const sf::Color& color, Layer layer)
{
	for (int y = top; y < top + height; ++y)
		for (int x = left; x < left + width; ++x)
			setColor(x, y, color, layer);
}

void Console::brightenChar(int x, int y, float amount)
{
	if (!isInBounds(x, y))
		return;

	const int cell = x + y * size.x;
	sf::Uint8 alpha = 0;

	if (top[cell] == TopGlyph)
		alpha = getAlpha(x, y, TextLayer);
	else if (top[cell] == TopSprite)
		alpha = getAlpha(x, y, Sprites);
	else if (hasGround[cell])
		alpha = getAlpha(x, y, Ground);

	setColorA(x, y, static_cast<sf::Uint8>(alpha + (255 - alpha) * amount));
}

void Console::setColorA(int x, int y, sf::Uint8 alpha)
{
	if (!isInBounds(x, y))
		return;

	// Only change quads that are really used, hidden ones must stay hidden
	const int cell = x + y * size.x;

	if (hasGround[cell])
		setAlpha(x, y, Ground, alpha);

	if (top[cell] == TopGlyph)
		setAlpha(x, y, TextLayer, alpha);
	else if (top[cell] == TopSprite)
		setAlpha(x, y, Sprites, alpha);
}

const sf::Vector2i& Console::getSize() const
{
	return size;
}

const sf::Vector2f& Console::getTileSize() const
{
	return tileSize;
}

bool Console::isInBounds(int x, int y) const
{
	return x >= 0 && x < size.x && y >= 0 && y < size.y;
}

void Console::draw(sf::RenderTarget& target, sf::RenderStates states) const
{
	states.transform *= getTransform();

	for (int i = 0; i < LayerCount; ++i)
	{
		if (!layers[i].empty())
		{
			if (i == TextLayer)
				states.texture = &texture;
			else if (i == Ground || i == Sprites)
				states.texture = tileset;
			else
				states.texture = nullptr;

			target.draw(&layers[i][0], layers[i].size(), sf::Quads, states);
		}
	}
}
