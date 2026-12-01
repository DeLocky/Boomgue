#pragma once

enum class Language { English, Russian };
inline Language language = Language::English;

void loadLanguage();
void toggleLanguage();

inline bool isRussian()
{
	return language == Language::Russian;
}

inline const wchar_t* translate(const wchar_t* english, const wchar_t* russian)
{
	return isRussian() ? russian : english;
}

#include <string>
#include <string_view>

std::wstring localize(std::wstring_view english);
