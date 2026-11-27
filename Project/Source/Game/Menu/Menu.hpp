#pragma once

#include "../../Utility/ResorceManager.hpp"
#include "Console.hpp"


class Menu {
public:
	Menu();
	void StartMenu();
private:
	void LoadResources();

private:
	ResourceManager resources;
	std::unique_ptr<Console> console;
};