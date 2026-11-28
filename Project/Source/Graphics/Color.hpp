#pragma once

#include <SFML/Graphics/Color.hpp>

namespace Color
{
	// DawnBringer's 16 Color Palette v1.0
	// http://pixeljoint.com/forum/forum_posts.asp?TID=12795
	constexpr sf::Color Black(20, 12, 28);
	constexpr sf::Color DarkViolet(68, 36, 52);
	constexpr sf::Color DarkBlue(48, 52, 109);
	constexpr sf::Color DarkGray(78, 74, 78);
	constexpr sf::Color DarkBrown(133, 76, 48);
	constexpr sf::Color DarkGreen(52, 101, 36);
	constexpr sf::Color Red(208, 70, 72);
	constexpr sf::Color Gray(117, 113, 97);
	constexpr sf::Color Blue(89, 125, 206);
	constexpr sf::Color Brown(210, 125, 44);
	constexpr sf::Color LightGray(133, 149, 161);
	constexpr sf::Color Green(109, 170, 44);
	constexpr sf::Color Pink(210, 170, 153);
	constexpr sf::Color Cyan(109, 194, 202);
	constexpr sf::Color Yellow(218, 212, 94);
	constexpr sf::Color White(222, 238, 214);

	// Colors for UI (windows, menus, hints)
	constexpr sf::Color WindowBg(0, 0, 0, 200); // semi-transparent, the map is still visible behind
	constexpr sf::Color Border = LightGray;
	constexpr sf::Color Title = Yellow;
	constexpr sf::Color Hint = DarkGray;
	constexpr sf::Color Key = Yellow; // keys in help ("F1", "Esc" ...)
	constexpr sf::Color Tip = Cyan; // hints at the bottom of the screen

	// k = 1 - the same color, k = 0 - black. Alpha is not changed
	inline sf::Color darker(const sf::Color& color, float k)
	{
		return sf::Color(static_cast<std::uint8_t>(color.r * k),
			static_cast<std::uint8_t>(color.g * k),
			static_cast<std::uint8_t>(color.b * k),
			color.a);
	}
}
