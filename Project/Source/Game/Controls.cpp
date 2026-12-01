#include "Controls.hpp"
#include "WorldSave.hpp"
#include <algorithm>
#include <fstream>

namespace
{
	using namespace Controls;
	using K = sf::Keyboard;
	using Keys = std::array<Key, actions.size()>;
	Keys defaults()
	{
		Keys keys{};
		std::transform(actions.begin(), actions.end(), keys.begin(),
			[](const Binding& action) { return action.action; });
		return keys;
	}

	bool usable(Key k)
	{
		return k >= K::A && k < K::KeyCount && k != K::Escape && k != K::Enter
			&& k != K::F9 && k != K::F11 && !(k >= K::LControl && k <= K::RSystem);
	}

	Keys& keys()
	{
		static Keys state = []
		{
			std::ifstream in(WorldSave::dataPath("controls.txt"));
			Keys loaded{};
			for (std::size_t row = 0; row < loaded.size(); ++row)
			{
				int raw;
				if (!(in >> raw))
				{
					if (!in.eof() || row + 1 != loaded.size())
						return defaults();
					const auto end = loaded.begin() + row;
					// Older files have no binding for the tree. Prefer O or the next free key.
					for (int offset = 0; offset < K::KeyCount; ++offset)
					{
						const auto candidate = static_cast<Key>((K::O + offset) % K::KeyCount);
						if (usable(candidate) && std::find(loaded.begin(), end, candidate) == end)
						{
							loaded[row] = candidate;
							break;
						}
					}
				}
				else
				{
					if (raw < 0 || raw >= K::KeyCount || !usable(static_cast<Key>(raw)))
						return defaults();
					loaded[row] = static_cast<Key>(raw);
				}
			}
			auto sorted = loaded;
			std::sort(sorted.begin(), sorted.end());
			if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end())
				return defaults();
			return loaded;
		}();
		return state;
	}

	bool save(const Keys& next)
	{
		std::ofstream out(WorldSave::dataPath("controls.txt"), std::ios::trunc);
		for (auto key : next)
			out << static_cast<int>(key) << '\n';
		out.close();
		if (!out)
			return false;
		keys() = next;
		return true;
	}
}

Controls::Key Controls::assigned(std::size_t row) { return keys()[row]; }

Controls::Key Controls::canonical(Key key)
{
	const auto found = std::find(keys().begin(), keys().end(), key);
	if (found != keys().end())
		return actions[found - keys().begin()].action;
	for (const auto& action : actions)
		if (action.action == key)
			return K::Unknown;
	return key;
}

bool Controls::assign(std::size_t row, Key key)
{
	if (!usable(key))
		return false;
	auto next = keys();
	const auto found = std::find(next.begin(), next.end(), key);
	if (found != next.end())
		std::swap(*found, next[row]);
	else
		next[row] = key;
	return save(next);
}

bool Controls::reset() { return save(defaults()); }

std::wstring Controls::name(Key key)
{
	if (key >= K::A && key <= K::Z)
		return std::wstring(1, L'A' + key - K::A);
	if (key >= K::Num0 && key <= K::Num9)
		return std::wstring(1, L'0' + key - K::Num0);
	if (key >= K::Numpad0 && key <= K::Numpad9)
		return L"Num " + std::to_wstring(key - K::Numpad0);
	if (key >= K::F1 && key <= K::F15)
		return L"F" + std::to_wstring(key - K::F1 + 1);
	switch (key)
	{
	case K::Up: return L"Up";
	case K::Down: return L"Down";
	case K::Left: return L"Left";
	case K::Right: return L"Right";
	case K::Home: return L"Home";
	case K::End: return L"End";
	case K::PageUp: return L"Page Up";
	case K::PageDown: return L"Page Down";
	case K::Space: return L"Space";
	case K::Tab: return L"Tab";
	case K::Backspace: return L"Backspace";
	case K::Insert: return L"Insert";
	case K::Delete: return L"Delete";
	case K::Pause: return L"Pause";
	case K::LBracket: return L"[";
	case K::RBracket: return L"]";
	case K::Semicolon: return L";";
	case K::Comma: return L",";
	case K::Period: return L".";
	case K::Quote: return L"'";
	case K::Slash: return L"/";
	case K::Backslash: return L"\\";
	case K::Tilde: return L"`";
	case K::Equal: return L"=";
	case K::Hyphen: return L"-";
	case K::Add: return L"Num +";
	case K::Subtract: return L"Num -";
	case K::Multiply: return L"Num *";
	case K::Divide: return L"Num /";
	case K::Menu: return L"Menu";
	default: return L"Key " + std::to_wstring(key);
	}
}
