#pragma once

namespace Bestiary
{
	enum class Knowledge { Hidden, Seen, Defeated };

	inline constexpr int victoriesToUnlock = 5;
	int victories(wchar_t glyph, int slot = 0);
	Knowledge get(wchar_t glyph, int slot = 0);
	void see(wchar_t glyph);
	void defeat(wchar_t glyph);
	const wchar_t* behavior(wchar_t glyph);
}
