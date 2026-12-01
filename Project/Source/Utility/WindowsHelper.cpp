#include "WindowsHelper.hpp"

#ifdef _WIN32
#include <Windows.h>
#endif

void centerWindow(sf::WindowHandle handle)
{
#ifdef _WIN32
	HWND hWnd = handle;

	RECT rect;
	GetClientRect(hWnd, &rect);

	LONG style = GetWindowLong(hWnd, GWL_STYLE);

	// Center the window
	int left = (GetSystemMetrics(SM_CXSCREEN) - (rect.right - rect.left)) / 2;
	int top = (GetSystemMetrics(SM_CYSCREEN) - (rect.bottom - rect.top)) / 2;

	if (!(style & WS_POPUP)) // style != sf::Style::None
	{
		// NOTE: SFML centers sf::Window by default, but it is not exactly centered.

		// SM_CXSIZEFRAME, SM_CYSIZEFRAME - the thickness of the sizing border around a resizable window
		// SM_CXPADDEDBORDER - the amount of border padding for captioned windows
		// SM_CYCAPTION - the height of the caption area

		left -= GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
		top -= GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CXPADDEDBORDER);
	}

	SetWindowPos(hWnd, NULL, left, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	// NOTE: A borderless window (sf::Style::None) works as exclusive fullscreen if the resolution is maximum,
	//       Disabling WS_POPUP flag fixes this problem.

	SetWindowLong(hWnd, GWL_STYLE, style & ~WS_POPUP);
#endif
}

sf::View fitGameView(sf::Vector2u scene, sf::Vector2u window)
{
	const float width = static_cast<float>(scene.x);
	const float height = static_cast<float>(scene.y);
	sf::View view(sf::FloatRect(0.f, 0.f, width, height));
	if (window.x == 0 || window.y == 0)
		return view;

	const float sceneAspect = width / height;
	const float windowAspect = static_cast<float>(window.x) / window.y;
	if (windowAspect > sceneAspect)
	{
		const float area = sceneAspect / windowAspect;
		view.setViewport(sf::FloatRect((1.f - area) / 2.f, 0.f, area, 1.f));
	}
	else
	{
		const float area = windowAspect / sceneAspect;
		view.setViewport(sf::FloatRect(0.f, (1.f - area) / 2.f, 1.f, area));
	}
	return view;
}
