#include "Menu.hpp"

#include <iostream>
 
Menu::Menu() {

}

void Menu::StartMenu() {
	LoadResources();


}

void Menu::LoadResources() {

	resources.loadFont(FontID::Console, "Fonts/VT220-mod.ttf");
	resources.loadFont(FontID::UI, "Fonts/VT220-mod.ttf");

}
