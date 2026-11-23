#include "../Menu/Menu.hpp"

#include <exception>
#include <iostream>

int main()
{

	try
	{
		Menu menu;
		menu.StartMainMenu();

		return EXIT_SUCCESS;
	}
	catch (const std::exception& e)
	{
		std::cout << e.what() << '\n';
		std::cout << "Press Enter to exit... ";
		std::cin.get();

		return EXIT_FAILURE;
	}
}
