#pragma once

#include <SFML/Window/WindowHandle.hpp>
#include <SFML/Graphics/View.hpp>

void centerWindow(sf::WindowHandle handle);
sf::View fitGameView(sf::Vector2u scene, sf::Vector2u window);
