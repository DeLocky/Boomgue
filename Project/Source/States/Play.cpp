#include "Play.hpp"
#include "Help.hpp"
#include "Inventory.hpp"
#include "Title.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/WorldSave.hpp"
#include "../Game/Status.hpp"
#include "../Game/Controls.hpp"
#include "../Game/Bestiary.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../World/ActorPlayer.hpp"
#include "../Action/ItemAction.hpp"
#include "../Utility/Language.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/VertexArray.hpp>
#include <SFML/Graphics/ConvexShape.hpp>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <numeric>
#include <fstream>

namespace
{
	struct SkillBranch
	{
		sf::Vector2i direction;
		const wchar_t* name;
		const wchar_t* localizedName;
		const wchar_t* details[2];
		const wchar_t* localizedDetails[2];
		std::array<unsigned, 5> icon;
	};

	const SkillBranch branches[] = {
		{{-1, 0}, L"Health", L"Здоровье",
			{L"+4 maximum HP", L"+6 maximum HP"}, {L"+4 к запасу ОЗ", L"+6 к запасу ОЗ"},
			{0b01010, 0b11111, 0b11111, 0b01110, 0b00100}},
		{{0, -1}, L"Strength", L"Сила",
			{L"+1 strength. Improves attacks.", L"+1 strength. Improves attacks."},
			{L"+1 к силе. Усиливает атаки.", L"+1 к силе. Усиливает атаки."},
			{0b00011, 0b00110, 0b01100, 0b11100, 0b11010}},
		{{1, 0}, L"Defense", L"Защита",
			{L"+1 defense. Enemies hit less often.", L"+1 defense. Enemies hit less often."},
			{L"+1 к защите. Враги реже попадают.", L"+1 к защите. Враги реже попадают."},
			{0b11111, 0b11011, 0b11011, 0b01110, 0b00100}},
	};

	class DeveloperScreen : public State
	{
	public:
		DeveloperScreen(bool hasWorld, bool mapAvailable)
			: testSelected(!mapAvailable), hasWorld(hasWorld), mapAvailable(mapAvailable)
		{
			loadTestSettings();
		}
		bool isDeveloperScreen() const override { return true; }

		void toggleDeveloperScreen() override
		{
			if (arena)
			{
				getWorld().stopCombatTest();
				arena = false;
			}
			stack->popState();
		}
		void update(sf::Time dt) override
		{
			if (arena && !showStats)
			{
				auto& world = getWorld();
				if (world.getPendingIdentification() >= Inventory::IdPotion && !world.isTurnAnimating())
				{
					stack->pushState(std::make_unique<Inventory>(world.getPlayerActor(),
						static_cast<Inventory::Mode>(world.getPendingIdentification())));
					return;
				}
				world.update(dt);
			}
			else if (previewLoader && previewFrameShown)
			{
				previewFrameShown = false;
				if (floors.size() == previewFloorCount)
					previewLoader.reset();
				else if (auto floor = previewLoader->next())
					floors.push_back(std::move(*floor));
				else
					previewLoader.reset();
			}
		}
		bool blocksUpdatesBelow() const override { return true; }

		void handleKeyboard(sf::Keyboard::Key key) override
		{
			if (previewLoader)
			{
				if (key == sf::Keyboard::Escape)
				{
					previewLoader.reset();
					showMaps = false;
				}
				return;
			}
			if (arena)
			{
				const auto command = Controls::canonical(key);
				if (command == sf::Keyboard::E)
				{
					stack->pushState(std::make_unique<Inventory>(getWorld().getPlayerActor()));
					return;
				}
				if (key == sf::Keyboard::S || (showStats && key == sf::Keyboard::Escape))
				{
					showStats = !showStats;
					return;
				}
				if (showStats)
					return;
				if (key == sf::Keyboard::Escape)
				{
					getWorld().stopCombatTest();
					arena = false;
					return;
				}
				if (key == sf::Keyboard::R)
					startArena();
				else
				{
					auto& world = getWorld();
					auto& hero = world.getPlayerActor();
					if (command != sf::Keyboard::A && command != sf::Keyboard::D && command != sf::Keyboard::T)
						world.handleKeyboard(command);
					else if (!world.isTurnAnimating())
						stack->pushState(std::make_unique<Inventory>(hero, command == sf::Keyboard::A ? Inventory::Apply
							: command == sf::Keyboard::D ? Inventory::Drop : Inventory::Throw));
				}
				return;
			}
			if (setup)
			{
				handleSetupKey(key);
				return;
			}
			if (mapAvailable && !showMaps && (key == sf::Keyboard::Up || key == sf::Keyboard::Down))
			{
				testSelected = !testSelected;
				return;
			}
			if (key == sf::Keyboard::Escape)
			{
				if (showMaps)
					showMaps = false;
				else
					stack->popState();
			}
			else if (!showMaps && (key == sf::Keyboard::Enter || key == sf::Keyboard::Space))
			{
				if (testSelected)
				{
					setup = true;
					return;
				}
				floors.clear();
				previewLoader.emplace(getWorld());
				previewFrameShown = false;
				selected = 0;
				showMaps = true;
			}
			else if (showMaps && key == sf::Keyboard::G)
				guideOverlay = !guideOverlay;
			else if (showMaps && !floors.empty())
			{
				const int count = static_cast<int>(floors.size());
				if (key == sf::Keyboard::Right || key == sf::Keyboard::Down)
					selected = (selected + 1) % count;
				else if (key == sf::Keyboard::Left || key == sf::Keyboard::Up)
					selected = (selected + count - 1) % count;
			}
		}

		void drawBefore() override
		{
			if (arena)
				getWorld().draw(*console);
		}

		void drawAfter() override
		{
			if (arena)
				console->clear();
		}

		void drawScene(sf::RenderTarget& target) override
		{
			if (!arena)
				return;
			auto& world = getWorld();
			const auto ui = target.getView();
			sf::RectangleShape background(ui.getSize());
			background.setFillColor(sf::Color::Black);
			target.draw(background);
			const auto tile = console->getTileSize();
			auto viewport = ui.getViewport();
			viewport.top += viewport.height * console->getPosition().y / ui.getSize().y;
			viewport.height *= console->getSize().y * tile.y / ui.getSize().y;
			const auto& map = world.getLevel();
			const sf::Vector2f mapSize{tile.x * map.width, tile.y * map.height};
			const float aspect = ui.getSize().x / (console->getSize().y * tile.y);
			const float width = std::max(mapSize.x + tile.x * 2.f, (mapSize.y + tile.y * 2.f) * aspect);
			sf::View view(mapSize / 2.f, {width, width / aspect});
			view.setViewport(viewport);
			target.setView(view);
			target.draw(world.getMapConsole());
			target.setView(ui);
		}

		void drawOverlay(sf::RenderTarget& target) override
		{
			const auto size = target.getView().getSize();
			const sf::Color accent(245, 204, 139), muted(180, 191, 189), secondColor(108, 225, 195);
			const auto box = [&](sf::FloatRect rect, sf::Color fill, sf::Color outline = sf::Color::Transparent)
			{
				sf::RectangleShape shape({rect.width, rect.height});
				shape.setPosition(rect.left, rect.top);
				shape.setFillColor(fill);
				shape.setOutlineColor(outline);
				shape.setOutlineThickness(-1.f);
				target.draw(shape);
			};
			const auto text = [&](const std::wstring& string, float x, float y, unsigned scale, sf::Color color)
			{
				sf::Text label(string, getUiFont(), scale);
				const auto bounds = label.getLocalBounds();
				label.setPosition(x - bounds.left - bounds.width / 2.f, y - bounds.top);
				label.setFillColor(color);
				target.draw(label);
			};
			if (!arena)
			{
				box({0, 0, size.x, size.y}, sf::Color(12, 15, 20));
				text(translate(L"Developer screen", L"Экран разработчика"), size.x / 2.f, 31, 29, accent);
			}
			if (previewLoader)
			{
				const float x = size.x / 2.f;
				const float y = size.y / 2.f;
				const int percentage = static_cast<int>(100 * floors.size() / previewFloorCount);
				text(translate(L"Loading map", L"Загрузка карты"), x, y - 70.f, 24, muted);
				text(std::to_wstring(percentage) + L"%", x, y - 28.f, 30, accent);
				box({x - 130.f, y + 22.f, 260.f, 8.f}, sf::Color(47, 57, 65));
				if (percentage > 0)
					box({x - 130.f, y + 22.f, 2.6f * percentage, 8.f}, accent);
				text(translate(L"Esc: cancel", L"Esc: отмена"), x, y + 53.f, 16, muted);
				previewFrameShown = true;
				return;
			}
			if (arena)
			{
				auto& world = getWorld();
				if (!showStats)
					return;
				const float center = size.x / 2.f;
				box({center - 150.f, 100, 300, 410}, sf::Color(18, 22, 29, 246), accent);

				const auto& hero = world.getPlayerActor();
				const auto fraction = [](int a, int b) { return std::to_wstring(a) + L"/" + std::to_wstring(b); };
				float y = 128.f;
				const auto stat = [&](const std::wstring& label, const std::wstring& value)
				{
					text(label + L" " + value, center, y, 15, muted);
					y += 20.f;
				};
				text(translate(L"Combat test", L"Тест боя"), center, y, 21, accent);
				y += 30.f;
				stat(translate(L"HP", L"ОЗ"), fraction(hero.getHp(), hero.getMaxHp()));
				stat(translate(L"Armor", L"Броня"), std::to_wstring(hero.getArmor()));
				stat(translate(L"Noise", L"\u0428\u0443\u043c"), std::to_wstring(hero.getNoise())
					+ translate(L"   Speed ", L"   \u0421\u043a\u043e\u0440\u043e\u0441\u0442\u044c ") + std::to_wstring(hero.getSpeed()));
				stat(translate(L"Strength", L"Сила"), fraction(hero.getStr(), hero.getMaxStr()));
				stat(translate(L"Level / XP", L"Уровень / опыт"), world.isDamageFreeTest() ? L"-1 / 0" : fraction(hero.getLevel(), hero.getExp()));
				stat(translate(L"Turn", L"Ход"), std::to_wstring(world.testTurns()));
				stat(translate(L"Damage taken", L"Получено урона"), std::to_wstring(world.testDamage()));
				stat(translate(L"Last turn", L"За последний ход"), std::to_wstring(world.testLastDamage()));
				if (const auto source = world.testDamageSource())
					stat(translate(L"Attacker", L"Атаковал"), Actor::getMonsterName(source));
				stat(translate(L"Damage dealt", L"Нанесено урона"), std::to_wstring(world.testDamageDealt()));
				stat(translate(L"Last attack", L"За последнюю атаку"), std::to_wstring(world.testLastDamageDealt()));
				if (hero.hasFlag(Actor::IsImmobilized) || hero.hasFlag(Actor::NoCommand))
					stat(translate(L"Unable to act", L"Обездвиживание"), L"");
				else if (hero.hasFlag(Actor::IsHeld))
					stat(translate(L"Held", L"Удержание"), L"");
				const Actor* nearest = nullptr;
				auto best = 100000;
				world.getLevel().foreachActors([&](Actor& enemy)
				{
					const auto delta = enemy.getPosition() - hero.getPosition();
					const int distance = delta.x * delta.x + delta.y * delta.y;
					if (enemy.getType() == Actor::Enemy && distance < best)
					{
						best = distance;
						nearest = &enemy;
					}
				});
				if (nearest)
				{
					y += 10.f;
					stat(nearest->hasFlag(Actor::IsHarmlessSnake) ? Actor::harmlessSnakeName() : Actor::getMonsterName(nearest->getChar()), L"");
					stat(translate(L"HP", L"ОЗ"), fraction(nearest->getHp(), nearest->getMaxHp()));
					stat(translate(L"Armor", L"Броня"), std::to_wstring(nearest->getArmor()));
					stat(translate(L"Level", L"Уровень"), std::to_wstring(nearest->getLevel())
						+ translate(L"   Speed ", L"   \u0421\u043a\u043e\u0440\u043e\u0441\u0442\u044c ") + std::to_wstring(nearest->getSpeed()));
					const auto dice = nearest->getDamage();
					stat(translate(L"Melee", L"Ближний бой"), std::wstring(dice.begin(), dice.end()));
				}
				text(translate(L"S / Esc: close", L"S / Esc: закрыть"), center, 480, 15, accent);
				return;
			}
			if (setup)
			{
				text(translate(L"Test room settings", L"Настройки тестовой комнаты"), size.x / 2.f, 78, 22, accent);
				const sf::Color panel(18, 22, 29), selectionColor(35, 64, 60), border(62, 78, 83);
				const bool catalog = setupFocus == SetupFocus::Catalog;
				const auto fit = [&](std::wstring value, float width, unsigned fontSize)
				{
					if (sf::Text(value, getUiFont(), fontSize).getLocalBounds().width <= width)
						return value;
					while (!value.empty() && sf::Text(value + L"...", getUiFont(), fontSize).getLocalBounds().width > width)
						value.pop_back();
					return value + L"...";
				};
				const auto column = [&](int index, float x, float width, const wchar_t* title, int current, int count,
					const auto& nameAt, const auto& countAt, const auto& colorAt, const auto& glyphAt)
				{
					const bool focused = catalog && setupColumn == index;
					box({x, 118, width, 232}, panel, focused ? accent : border);
					text(title, x + width / 2.f, 130, 22, focused ? accent : muted);
					const int rows = std::min(count, 5);
					const int first = std::clamp(current - rows / 2, 0, count - rows);
					for (int row = 0; row < rows; ++row)
					{
						const int entry = first + row;
						const int value = countAt(entry);
						const float y = 166.f + row * 31.f;
						if (entry == current)
							box({x + 5.f, y, width - 10.f, 27}, selectionColor, focused ? accent : border);
						const auto nameColor = colorAt(entry, entry == current ? sf::Color::White : muted);
						const auto glyph = glyphAt(entry);
						if (glyph != L'\0')
							text(std::wstring(1, glyph), x + 24.f, y + 5.f, 18, nameColor);
						text(fit(nameAt(entry), width - (glyph != L'\0' ? 87.f : 52.f), 18),
							x + width / 2.f, y + 5.f, 18, nameColor);
						text(std::to_wstring(value), x + width - 19.f, y + 5.f, 18, value > 0 ? accent : muted);
					}
					text(std::to_wstring(current + 1) + L" / " + std::to_wstring(count),
						x + width / 2.f, 326, 16, muted);
				};
				const auto enemyColor = [&](int index, sf::Color fallback)
				{
					const auto glyph = index == harmlessSnakeIndex ? L'S' : static_cast<wchar_t>(L'A' + index);
					if (glyph == L'B' || glyph == L'C' || glyph == L'E' || glyph == L'K' || glyph == L'R' || glyph == L'S' || glyph == L'U')
						return sf::Color(118, 226, 151);
					return fallback;
				};
				const auto defaultColor = [](int, sf::Color color) { return color; };
				column(0, 18, 248, translate(L"Enemies", L"Мобы"), enemyType, testEnemyTypes,
					[&](int i) { return enemyName(i); }, [&](int i) { return i == harmlessSnakeIndex ? harmlessSnakeCount : enemies[i]; }, enemyColor, [&](int i)
					{ return i == harmlessSnakeIndex ? L'S' : static_cast<wchar_t>(L'A' + i); });
				column(1, 276, 248, translate(L"Items", L"Вещи"), selectedItem, static_cast<int>(World::testItems.size()),
					[&](int i)
					{
						auto name = World::testItems[i].name();
						const auto prefix = name.find(isRussian() ? L": " : L" of ");
						if (prefix != std::wstring::npos)
							name.erase(0, prefix + (isRussian() ? 2 : 4));
						return name;
					}, [&](int i) { return items[i]; }, defaultColor,
					[](int i) { return Item::glyph(World::testItems[i].type); });
				column(2, 534, 248, translate(L"Effects", L"Эффекты"), selectedEffect, static_cast<int>(World::testEffectFlags.size()),
					[&](int i) { return std::wstring(effectText(i).name); }, [&](int i) { return effects[enemyType][i]; }, defaultColor, [](int) { return L'\0'; });

				const auto button = [&](float x, float width, const std::wstring& label, SetupFocus focus)
				{
					const bool active = setupFocus == focus;
					box({x, 565, width, 42}, active ? selectionColor : panel, active ? accent : border);
					text(label, x + width / 2.f, 576, 20, active ? sf::Color::White : muted);
				};
				button(18, 228, translate(L"Hero level  ", L"Уровень героя  ") + std::to_wstring(testHeroLevel)
					+ (testHeroLevel == World::damageFreeHeroLevel ? translate(L" (no damage)", L" (без урона)") : L""), SetupFocus::Level);
				button(257, 233, translate(L"Start test room", L"Начать тест"), SetupFocus::Start);
				text(translate(L"Items: ", L"Вещей: ") + std::to_wstring(totalItems()) + L"/" + std::to_wstring(maxExtraItems),
					639, 576, 18, muted);
				text(translate(L"Tab: switch   Up/Down: select   Left/Right: quantity   Esc: back",
					L"Tab: переключить   Вверх/вниз: выбрать   Влево/вправо: количество   Esc: назад"),
					size.x / 2.f, 624, 17, muted);

				if (catalog)
				{
					const float center = size.x / 2.f;
					box({center - 362.f, 365, 724, 188}, sf::Color(10, 13, 16, 248), accent);
					float y = 373.f;

					const auto wrapped = [&](const std::wstring& content, float& y, sf::Color color, unsigned fontSize = 18)
					{
						std::wistringstream words(content);
						std::wstring line, word;
						while (words >> word)
						{
							const auto joined = line.empty() ? word : line + L" " + word;
							if (!line.empty() && sf::Text(joined, getUiFont(), fontSize).getLocalBounds().width > 679.f)
							{
								text(line, center, y, fontSize, color);
								y += fontSize + 2.f;
								line = word;
							}
							else
								line = joined;
						}
						if (!line.empty())
						{
							text(line, center, y, fontSize, color);
							y += fontSize + 2.f;
						}
					};
				if (setupColumn == 1)
				{
					const auto& item = World::testItems[selectedItem];
					wrapped(std::wstring(1, Item::glyph(item.type)) + L"  " + item.name(), y, accent, 22);
					y += 10;
					wrapped(item.stats(), y, sf::Color::White);
					wrapped(Inventory::itemMechanic(item.type, item.which), y, muted);
				}
				else if (setupColumn == 2)
				{
					const auto details = effectText(selectedEffect);
					wrapped(details.name, y, accent, 22);
					y += 10;
					wrapped(translate(L"Applies to: ", L"Получатель: ") + enemyName(enemyType), y, sf::Color::White);
					wrapped(details.description, y, muted);
					wrapped(translate(L"Duration is in turns, 0 to 12.", L"Длительность от 0 до 12 ходов."), y, muted);
				}
				else
				{
					const bool reed = enemyType == harmlessSnakeIndex;
					const auto glyph = reed ? L'S' : static_cast<wchar_t>(L'A' + enemyType);
					wrapped(std::wstring(1, glyph) + L"  " + enemyName(enemyType), y, enemyColor(enemyType, accent), 22);
						y += 4;
						const auto stats = Actor::getMonsterStats(glyph, World::combatTestDepth);
					wrapped(translate(L"HP: ", L"ОЗ: ") + std::to_wstring(stats.level) + L"-" + std::to_wstring(stats.level * 8)
						+ translate(L"   Armor: ", L"   Броня: ") + std::to_wstring(stats.armor)
						+ translate(L"   Suggested hero level: ", L"   Уровень героя от ")
						+ std::to_wstring(stats.level + (glyph == L'C' || glyph == L'U' ? 2 : 0)), y, sf::Color::White);
					std::wstring melee(stats.damage.begin(), stats.damage.end());
					std::replace(melee.begin(), melee.end(), L'x', L'd');
					if (reed) melee = L"0";
					if (glyph == L'F') melee = translate(L"starts at 1 and grows", L"от 1, урон растёт");
					wrapped(translate(L"Melee: ", L"Ближний бой: ") + melee, y, sf::Color::White);
					if (glyph == L'C' || glyph == L'U')
					{
						const auto damage = glyph == L'C' ? Actor::centaurArrow : Actor::unicornCharge;
						wrapped(translate(glyph == L'C' ? L"Arrow: " : L"Charge: ", glyph == L'C' ? L"Стрела: " : L"Таран: ")
							+ std::to_wstring(damage.minimum()) + L"-" + std::to_wstring(damage.maximum()), y, sf::Color::White);
					}
					y += 7;
					wrapped(reed ? translate(
						L"Wakes at four tiles, circles at three and circles the hero closer in. The first attack against the awake snake always misses and triggers a roll. Later attacks miss 75% of the time. It flees, presses down when trapped, and heals after ten turns asleep.",
						L"Просыпается на четырёх клетках, кружит на трёх и обходит героя вблизи. Первая атака по бодрствующей змее всегда промахивается и вызывает перекат. Дальше шанс промаха 75%. В панике убегает, прижимается к полу в ловушке и лечится после десяти ходов сна.")
						: Bestiary::behavior(glyph), y, muted, 18);
				}
				}

				if (editedCount)
				{
					const float center = size.x / 2.f;
					box({0, 0, size.x, size.y}, sf::Color(0, 0, 0, 145));
					box({center - 163.f, 232, 326, 154}, panel, accent);
					const auto name = setupColumn == 1 ? World::testItems[selectedItem].name()
						: setupColumn == 2 ? std::wstring(effectText(selectedEffect).name) : enemyName(enemyType);
					text(fit(name, 300.f, 20), center, 248, 20, setupColumn == 0 ? enemyColor(enemyType, accent) : accent);
					const auto count = translate(setupColumn == 2 ? L"Turns" : L"Count", setupColumn == 2 ? L"Ходы" : L"Количество");
					text(std::wstring(count) + L"   <   " + std::to_wstring(*editedCount) + L"   >",
						center, 291, 23, sf::Color::White);
					text(translate(L"Enter / Space: apply   Esc: cancel", L"Enter / пробел: принять   Esc: отмена"),
						center, 348, 16, muted);
				}

				return;
			}
			if (!showMaps)
			{
				for (int row = 0; row < 2; ++row)
				{
					const bool active = row == static_cast<int>(testSelected);
					const float y = 180.f + row * 71.f;
					box({size.x / 2.f - 140, y, 280, 62}, active ? sf::Color(35, 64, 60) : sf::Color(18, 22, 29),
						active ? accent : muted);
					text(row == 0 ? (mapAvailable ? translate(L"Map", L"Карта") : translate(L"Map unavailable", L"Карта недоступна")) : translate(L"Test room", L"Тестовая комната"),
						size.x / 2.f, y + 22, 24, active ? sf::Color::White : muted);
				}
				return;
			}

			const auto drawMap = [&](const World::FloorPreview& floor, sf::FloatRect rect, bool overlay = false, bool guideOnly = false)
			{
				const auto tile = console->getTileSize();
				int minX = floor.size.x, minY = floor.size.y, maxX = -1, maxY = -1;
				for (int y = 0; y < floor.size.y; ++y)
					for (int x = 0; x < floor.size.x; ++x)
						if (floor.cells[x + y * floor.size.x] != Tile::Unused)
						{
							minX = std::min(minX, x);
							minY = std::min(minY, y);
							maxX = std::max(maxX, x);
							maxY = std::max(maxY, y);
						}
				for (const auto& band : floor.generationFrames)
				{
					minX = std::min(minX, band.left);
					minY = std::min(minY, band.top);
					maxX = std::max(maxX, band.left + band.width - 1);
					maxY = std::max(maxY, band.top + band.height - 1);
				}
				if (maxX < minX || maxY < minY)
					return;
				const float width = (maxX - minX + 1) * tile.x;
				const float height = (maxY - minY + 1) * tile.y;
				const float scale = std::min(rect.width / width, rect.height / height);
				const auto cellSize = tile * scale;
				const float left = rect.left + (rect.width - width * scale) / 2.f - minX * cellSize.x;
				const float top = rect.top + (rect.height - height * scale) / 2.f - minY * cellSize.y;
				sf::VertexArray pixels(sf::Quads);
				for (int y = 0; y < floor.size.y; ++y)
					for (int x = 0; x < floor.size.x; ++x)
					{
						const auto cell = floor.cells[x + y * floor.size.x];
						sf::Color color;
						switch (cell)
						{
						case Tile::Wall: color = sf::Color(67, 75, 88); break;
						case Tile::Floor: color = sf::Color(143, 156, 162); break;
						case Tile::Corridor: color = sf::Color(102, 119, 125); break;
						case Tile::Door: color = accent; break;
						case Tile::UpStairs: color = sf::Color(96, 238, 177); break;
						case Tile::DownStairs: color = sf::Color(111, 190, 255); break;
						case L'?': color = sf::Color(254, 121, 171); break;
						default: continue;
						}
						const float px = left + x * cellSize.x, py = top + y * cellSize.y;
						pixels.append({{px, py}, color});
						pixels.append({{px + cellSize.x, py}, color});
						pixels.append({{px + cellSize.x, py + cellSize.y}, color});
						pixels.append({{px, py + cellSize.y}, color});
					}
				if (!guideOnly)
					target.draw(pixels);
				if (!overlay && !guideOnly)
					return;

				const auto drawFigure = [&](const sf::IntRect& frame, int id, sf::Color color, bool turned)
				{
					const int shape = id / 2;
					const float sign = id % 2 == 0 ? 1.f : -1.f;
					std::vector<sf::Vector2f> points;
					bool closed = false;
					switch (shape)
					{
					case 0:
						for (int i = 0; i <= 24; ++i)
						{
							const float t = i / 24.f;
							if (floor.guideStyle >= 1)
								points.emplace_back(t, Dungeon::spineHeight(shape, t, sign > 0 ? 1 : -1));
							else
								points.emplace_back(0.5f + sign * Dungeon::guideAxis(shape, t), t);
						}
						break;
					case 1:
						if (floor.guideStyle >= 1)
							points = {{0.f, 0.5f}, {1.f, 0.5f}};
						else
							points = {{0.5f, 0.f}, {0.5f, 1.f}};
						break;
					case 2:
						for (int i = 0; i <= 3; ++i)
						{
							const float t = i / 3.f;
							if (floor.guideStyle >= 2)
								points.push_back(Dungeon::zigVertex(i, sign > 0 ? 1 : -1));
							else
								points.emplace_back(0.5f + sign * Dungeon::guideAxis(shape, t), t);
						}
						break;
					case 3:
						points = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
						closed = true;
						break;
					case 4:
						if (floor.guideStyle >= 1)
							points = {{0, 0}, {1, 1}, {0, 1}, {1, 0}};
						else
							points = {{0.35f, 0}, {0.65f, 0}, {0.65f, 0.35f}, {1, 0.35f}, {1, 0.65f}, {0.65f, 0.65f},
							{0.65f, 1}, {0.35f, 1}, {0.35f, 0.65f}, {0, 0.65f}, {0, 0.35f}, {0.35f, 0.35f}, {0.35f, 0}};
						break;
					case 5:
						for (int i = 0; i < 48; ++i)
						{
							const float angle = i * (6.2831853f / 48.f);
							points.emplace_back(0.5f + std::cos(angle) / 2.f, 0.5f + std::sin(angle) / 2.f);
						}
						closed = true;
						break;
					}
					const auto project = [&](sf::Vector2f point)
					{
						if (turned)
							point = {1.f - point.y, point.x};
						return sf::Vector2f(left + (frame.left + frame.width * point.x) * cellSize.x,
							top + (frame.top + frame.height * point.y) * cellSize.y);
					};
					if (closed)
					{
						sf::ConvexShape surface(points.size());
						for (std::size_t i = 0; i < points.size(); ++i)
							surface.setPoint(i, project(points[i]));
						surface.setFillColor(sf::Color(color.r, color.g, color.b, guideOnly ? 55 : 30));
						surface.setOutlineColor(color);
						surface.setOutlineThickness(-1.5f);
						target.draw(surface);
					}
					else
					{
						sf::VertexArray stroke(shape == 4 && floor.guideStyle >= 1 ? sf::Lines : sf::LineStrip);
						for (const auto& point : points)
							stroke.append({project(point), color});
						target.draw(stroke);
					}
				};
				if (!floor.generationFrames.empty() && floor.generationGuide >= 0)
					drawFigure(floor.generationFrames.front(), floor.generationGuide, accent, floor.turnedGuide == 1);
				if (floor.generationFrames.size() == 2 && floor.secondaryGuide >= 0)
					drawFigure(floor.generationFrames.back(), floor.secondaryGuide, secondColor, floor.turnedGuide == 2);
			};
			const auto title = [](const World::FloorPreview& floor)
			{
				return translate(L"Floor ", L"Этаж ") + std::to_wstring(floor.depth)
					+ (floor.generated ? L"" : translate(L" (preview)", L" (прогноз)"));
			};
			box({20, 86, 548, 460}, sf::Color(18, 22, 29), accent);
			if (!floors.empty())
			{
				const auto& focus = floors[selected];
				text(title(focus), 294, 112, 23, accent);
				drawMap(focus, {30, 143, 528, 255}, guideOverlay);
				const int guideId = focus.generationGuide;
				if (guideId < 0)
					text(translate(L"Original guide unknown", L"Исходная фигура неизвестна"), 294, 458, 17, muted);
				else
				{
					static constexpr const wchar_t* names[Dungeon::figureCount][2] = {
						{L"Arc", L"Дуга"}, {L"Line", L"Линия"}, {L"Zigzag", L"Зигзаг"},
						{L"Rectangle", L"Прямоугольник"}, {L"Cross", L"Крест"}, {L"Ellipse", L"Эллипс"},
					};
					const auto guideName = [&](int id)
					{
						return std::wstring(translate(names[id / 2][0], names[id / 2][1]));
					};
					const auto describe = [&](int id, std::size_t index, float y, sf::Color color)
					{
						auto label = guideName(id);
						if (index < focus.generationFrames.size())
						{
							const auto& frame = focus.generationFrames[index];
							label += L"   X " + std::to_wstring(frame.left) + L"   Y " + std::to_wstring(frame.top)
								+ L"    " + std::to_wstring(frame.width) + L" x " + std::to_wstring(frame.height);
						}
						text(label, 294, y, 16, color);
					};
					describe(guideId, 0, 403, accent);
					if (focus.secondaryGuide >= 0)
						describe(focus.secondaryGuide, 1, 427, secondColor);
					if (focus.generationFrames.empty())
						text(translate(L"Original shape not saved", L"Исходная геометрия фигуры не сохранена"),
							294, 459, 16, muted);
					else
						drawMap(focus, {30, 448, 528, 85}, false, true);
				}
			}
			for (int i = 0; i < static_cast<int>(floors.size()); ++i)
			{
				const float y = 86.f + 94.f * i;
				box({584, y, 196, 88}, sf::Color(18, 22, 29), i == selected ? accent : sf::Color(72, 83, 87));
				text(title(floors[i]), 682, y + 9, 15, i == selected ? accent : muted);
				drawMap(floors[i], {589, y + 27, 186, 55});
			}
			if (floors.size() < previewFloorCount)
				text(translate(L"Some floors could not be generated.", L"Часть этажей не удалось построить."),
					size.x / 2.f, 550, 16, muted);
			text(translate(L"Green: entry   Blue: exit   Pink: secret", L"Зелёный: вход   Синий: спуск   Розовый: тайник"),
				size.x / 2.f, 573, 16, muted);
			text(translate(L"Arrows: floor   G: show guides   Esc: back", L"Стрелки: этаж   G: фигуры   Esc: назад"),
				size.x / 2.f, 607, 18, accent);
		}
	private:
		static constexpr std::size_t previewFloorCount = 5;
		std::vector<World::FloorPreview> floors;
		std::optional<World::FloorPreviewLoader> previewLoader;
		bool previewFrameShown = false;
		int selected = 0;
		bool testSelected = false;
		bool setup = false;
		bool arena = false;
		static constexpr int harmlessSnakeIndex = 26;
		static constexpr int testEnemyTypes = harmlessSnakeIndex + 1;
		int harmlessSnakeCount = 0;
		int enemyType = L'C' - L'A';
		int testHeroLevel = 1;
		enum class SetupFocus { Catalog, Level, Start };
		SetupFocus setupFocus = SetupFocus::Catalog;
		int setupColumn = 0;
		int selectedItem = 0;
		int selectedEffect = 0;
		std::optional<int> editedCount;
		static constexpr int maxExtraItems = 24;
		std::vector<int> items = std::vector<int>(World::testItems.size());
		World::TestEffectDurations effects{};

		struct EffectText { const wchar_t* name; const wchar_t* description; };
		static EffectText effectText(int index)
		{
			const EffectText labels[] = {
				{translate(L"Haste", L"Ускорение"), translate(L"Speeds up the enemy. Some monsters can act twice in one turn.", L"Ускоряет врага. Некоторые монстры могут действовать дважды за ход.")},
				{translate(L"Slow", L"Замедление"), translate(L"The enemy acts every other turn.", L"Враг действует через ход.")},
				{translate(L"Confusion", L"Замешательство"), translate(L"Disrupts the enemy's tactics and can make it move in random directions.", L"Нарушает тактику врага и может заставить его двигаться в случайных направлениях.")},
				{translate(L"Invisibility", L"Невидимость"), translate(L"Hides the enemy from ordinary sight. Seeing invisible creatures reveals it.", L"Скрывает врага от обычного зрения. Эффект видения невидимого обнаруживает его.")},
				{translate(L"Cancellation", L"Подавление"), translate(L"Suppresses special abilities that can be cancelled.", L"Подавляет особые способности, на которые действует отмена магии.")},
				{translate(L"Held", L"Удержание"), translate(L"Prevents the enemy from acting until the effect expires or a hit wakes it.", L"Враг пропускает ходы до окончания эффекта или пока попадание не снимет удержание.")}
			};
			return labels[index];
		}

		std::wstring enemyName(int index) const
		{
			return index == harmlessSnakeIndex ? Actor::harmlessSnakeName() : Actor::getMonsterName(static_cast<wchar_t>(L'A' + index));
		}

		int& selection()
		{
			if (setupColumn == 1) return selectedItem;
			if (setupColumn == 2) return selectedEffect;
			return enemyType;
		}

		int& selectionCount()
		{
			if (setupColumn == 1) return items[selectedItem];
			if (setupColumn == 2) return effects[enemyType][selectedEffect];
			return enemyType == harmlessSnakeIndex ? harmlessSnakeCount : enemies[enemyType];
		}

		int totalItems() const
		{
			return std::accumulate(items.begin(), items.end(), 0);
		}

		int limitSelectionCount(int value)
		{
			const int limit = setupColumn == 1 ? std::min(4, maxExtraItems - totalItems() + selectionCount())
				: setupColumn == 2 ? 12 : 4;
			return std::clamp(value, 0, limit);
		}

		void loadTestSettings()
		{
			std::ifstream in(WorldSave::dataPath("test-room.txt"));
			std::string version;
			int level, reeds;
			if (!(in >> version >> level >> reeds) || version != "BOOMGUE-TEST-1")
				return;

			decltype(enemies) savedEnemies{};
			World::TestEffectDurations savedEffects{};
			for (auto& count : savedEnemies)
			{
				if (!(in >> count))
					return;
				count = std::clamp(count, 0, 4);
			}
			for (auto& durations : savedEffects)
				for (auto& duration : durations)
				{
					if (!(in >> duration))
						return;
					duration = std::clamp(duration, 0, 12);
				}

			int entries;
			if (!(in >> entries) || entries < 0 || entries > maxExtraItems)
				return;
			auto savedItems = std::vector<int>(items.size());
			int remaining = maxExtraItems;
			for (int entry = 0; entry < entries; ++entry)
			{
				int type, which, count;
				if (!(in >> type >> which >> count))
					return;
				const auto item = std::find_if(World::testItems.begin(), World::testItems.end(), [&](const auto& candidate)
					{ return static_cast<int>(candidate.type) == type && candidate.which == which; });
				if (item == World::testItems.end())
					continue;
				auto& amount = savedItems[item - World::testItems.begin()];
				remaining += amount;
				amount = std::clamp(count, 0, std::min(4, remaining));
				remaining -= amount;
			}
			testHeroLevel = level == World::damageFreeHeroLevel ? level : std::clamp(level, 1, World::maxCombatTestHeroLevel);
			harmlessSnakeCount = std::clamp(reeds, 0, 4);
			enemies = savedEnemies;
			effects = savedEffects;
			items = std::move(savedItems);
		}

		void saveTestSettings() const
		{
			const auto path = WorldSave::dataPath("test-room.txt");
			auto temporary = path;
			temporary += ".tmp";
			std::ofstream out(temporary, std::ios::trunc);
			out << "BOOMGUE-TEST-1 " << testHeroLevel << ' ' << harmlessSnakeCount << '\n';
			for (int count : enemies)
				out << count << ' ';
			out << '\n';
			for (const auto& durations : effects)
			{
				for (int duration : durations)
					out << duration << ' ';
				out << '\n';
			}
			out << std::count_if(items.begin(), items.end(), [](int count) { return count > 0; }) << '\n';
			for (std::size_t i = 0; i < items.size(); ++i)
				if (items[i] > 0)
				{
					const auto& item = World::testItems[i];
					out << static_cast<int>(item.type) << ' ' << item.which << ' ' << items[i] << '\n';
				}
			out.close();
			if (out)
			{
				std::error_code error;
				std::filesystem::rename(temporary, path, error);
			}
		}

		void setSelectionCount(int value)
		{
			const int next = limitSelectionCount(value);
			if (selectionCount() == next)
				return;
			selectionCount() = next;
			if (setupColumn == 2 && selectedEffect < 2 && next > 0)
				effects[enemyType][1 - selectedEffect] = 0;
			saveTestSettings();
		}

		void handleSetupKey(sf::Keyboard::Key key)
		{
			const bool confirm = key == sf::Keyboard::Enter || key == sf::Keyboard::Space;
			const bool horizontal = key == sf::Keyboard::Left || key == sf::Keyboard::Right;
			const bool vertical = key == sf::Keyboard::Up || key == sf::Keyboard::Down;
			if (editedCount)
			{
				if (key == sf::Keyboard::Escape)
					editedCount.reset();
				else if (confirm || key == sf::Keyboard::Tab)
				{
					setSelectionCount(*editedCount);
					editedCount.reset();
				}
				else if (horizontal || vertical)
				{
					const int step = key == sf::Keyboard::Left || key == sf::Keyboard::Down ? -1 : 1;
					*editedCount = limitSelectionCount(*editedCount + step);
				}
				if (key != sf::Keyboard::Tab)
					return;
			}
			if (key == sf::Keyboard::Escape)
				setup = false;
			else if (key == sf::Keyboard::Tab)
			{
				if (setupFocus == SetupFocus::Catalog)
				{
					if (setupColumn < 2)
						++setupColumn;
					else
						setupFocus = SetupFocus::Level;
				}
				else if (setupFocus == SetupFocus::Level)
					setupFocus = SetupFocus::Start;
				else
				{
					setupFocus = SetupFocus::Catalog;
					setupColumn = 0;
				}
			}
			else if (setupFocus == SetupFocus::Start)
			{
				if (confirm)
				{
					startArena();
					arena = true;
				}
			}
			else if (setupFocus == SetupFocus::Level)
			{
				if (horizontal || vertical)
				{
					const int previous = testHeroLevel;
					const bool increase = key == sf::Keyboard::Right || key == sf::Keyboard::Up;
					if (increase)
						testHeroLevel = testHeroLevel == World::damageFreeHeroLevel ? 1 : std::min(testHeroLevel + 1, World::maxCombatTestHeroLevel);
					else if (testHeroLevel > World::damageFreeHeroLevel)
						testHeroLevel = testHeroLevel == 1 ? World::damageFreeHeroLevel : testHeroLevel - 1;
					if (testHeroLevel != previous)
						saveTestSettings();
				}
			}
			else if (confirm)
				editedCount = selectionCount();
			else if (horizontal)
				setSelectionCount(selectionCount() + (key == sf::Keyboard::Right ? 1 : -1));
			else if (vertical || key == sf::Keyboard::PageUp || key == sf::Keyboard::PageDown)
			{
				const int count = setupColumn == 1 ? static_cast<int>(World::testItems.size())
					: setupColumn == 2 ? static_cast<int>(World::testEffectFlags.size()) : testEnemyTypes;
				const int step = key == sf::Keyboard::Up ? -1 : key == sf::Keyboard::Down ? 1
					: key == sf::Keyboard::PageUp ? -std::min(count, 10) : std::min(count, 10);
				auto& current = selection();
				current = (current + step + count) % count;
			}
		}

		bool hasWorld;
		bool mapAvailable;
		std::unique_ptr<World> standaloneWorld;
		bool showStats = false;

		void startArena()
		{
			if (!hasWorld && !standaloneWorld)
				standaloneWorld = std::make_unique<World>(0, true);
			auto& world = hasWorld ? getWorld() : *standaloneWorld;
			world.startCombatTest(enemies, testHeroLevel, harmlessSnakeCount, items, effects);
			showStats = false;
		}
		std::array<int, 26> enemies{};
		bool showMaps = false;
		bool guideOverlay = false;
	};

	class UpgradeTree : public State
	{
	public:
		explicit UpgradeTree(ActorPlayer& hero) : hero(hero) {}

		void handleKeyboard(sf::Keyboard::Key key) override
		{
			if (key == sf::Keyboard::Escape || Controls::canonical(key) == sf::Keyboard::O)
			{
				if (confirmReset)
					confirmReset = false;
				else
					stack->popState();
				return;
			}

			const bool accept = key == sf::Keyboard::Enter || key == sf::Keyboard::Space;
			if (confirmReset)
			{
				if (key == sf::Keyboard::Left || key == sf::Keyboard::Right)
					resetSelected = !resetSelected;
				else if (accept)
				{
					if (resetSelected)
					{
						hero.resetUpgrades();
						getWorld().updateStatus();
						playSound(SoundID::MenuSelect);
					}
					confirmReset = false;
				}
				return;
			}

			if (accept)
			{
				if (selectedBranch < 0)
				{
					confirmReset = true;
					resetSelected = false;
				}
				else if (hero.upgradeRank(upgrade(selectedBranch)) == tier - 1
					&& hero.buyUpgrade(upgrade(selectedBranch)))
				{
					getWorld().updateStatus();
					playSound(SoundID::MenuSelect);
				}
				return;
			}

			sf::Vector2i direction;
			switch (key)
			{
			case sf::Keyboard::Left: direction.x = -1; break;
			case sf::Keyboard::Right: direction.x = 1; break;
			case sf::Keyboard::Up: direction.y = -1; break;
			case sf::Keyboard::Down: direction.y = 1; break;
			default: return;
			}
			if (selectedBranch < 0)
			{
				for (int i = 0; i < 3; ++i)
					if (direction == branches[i].direction)
					{
						selectedBranch = i;
						tier = 1;
						break;
					}
			}
			else if (direction == -branches[selectedBranch].direction)
			{
				if (--tier == 0)
					selectedBranch = -1;
			}
			else if (direction == branches[selectedBranch].direction && tier == 1
				&& hero.upgradeRank(upgrade(selectedBranch)) > 0)
				tier = 2;
			playSound(SoundID::MenuMove);
		}

		void update(sf::Time) override {}
		bool blocksUpdatesBelow() const override { return true; }

		void drawOverlay(sf::RenderTarget& target) override
		{
			const auto size = target.getView().getSize();
			const sf::Vector2f origin(size.x / 2.f, size.y / 2.f);
			const sf::Color background(0, 0, 0), ink(230, 230, 230), accent(172, 255, 217);
			const sf::Color gold(245, 204, 139), selection(35, 64, 60), frame(106, 106, 106);
			const auto box = [&](sf::Vector2f pos, sf::Vector2f dimensions, sf::Color fill, sf::Color border = sf::Color::Transparent)
			{
				sf::RectangleShape shape(dimensions);
				shape.setPosition(pos);
				shape.setFillColor(fill);
				shape.setOutlineColor(border);
				shape.setOutlineThickness(-2.f);
				target.draw(shape);
			};
			const auto text = [&](const std::wstring& value, float x, float y, unsigned fontSize, sf::Color color)
			{
				sf::Text label(value, getUiFont(), fontSize);
				const auto bounds = label.getLocalBounds();
				label.setPosition(x - bounds.left - bounds.width / 2.f, y - bounds.top);
				label.setFillColor(color);
				target.draw(label);
			};
			const auto panel = [&](float x, float y, int columns, int rows)
			{
				constexpr float cellX = 10.f;
				constexpr float cellY = 20.f;
				const float width = columns * cellX;
				box({x, y}, {width, rows * cellY}, background);
				const auto border = L"+" + std::wstring(columns - 2, L'-') + L"+";
				text(border, x + width / 2.f, y + 4, 20, frame);
				text(border, x + width / 2.f, y + (rows - 1) * cellY + 4, 20, frame);
				for (int row = 1; row < rows - 1; ++row)
				{
					text(L"|", x + cellX / 2, y + row * cellY + 4, 20, frame);
					text(L"|", x + width - cellX / 2, y + row * cellY + 4, 20, frame);
				}
			};
			const auto node = [&](sf::Vector2f center, const std::array<unsigned, 5>& icon, bool bought, bool selected)
			{
				box(center - sf::Vector2f(24, 24), {48, 48}, bought ? sf::Color::White : (selected ? selection : background),
					selected ? accent : frame);
				for (int y = 0; y < 5; ++y)
					for (int x = 0; x < 5; ++x)
						if (icon[y] & (1u << (4 - x)))
							box(center + sf::Vector2f(x * 5.f - 12.f, y * 5.f - 12.f), {5, 5},
								bought ? sf::Color::Black : ink);
			};
			box({}, size, background);
			text(translate(L"Upgrade tree", L"Дерево навыков"), origin.x, 33, 30, gold);
			text(translate(L"Available points: ", L"Свободные очки: ") + std::to_wstring(hero.upgradePoints()),
				origin.x, 78, 20, accent);
			text(L"+------------------------------+", origin.x, 113, 20, frame);

			for (int i = 0; i < 3; ++i)
			{
				const auto& branch = branches[i];
				const int rank = hero.upgradeRank(upgrade(i));
				const sf::Vector2f step(branch.direction.x * 126.f, branch.direction.y * 81.f);
				for (int n = 1; n <= 1 + (rank > 0); ++n)
				{
					const auto center = origin + step * static_cast<float>(n);
					const sf::Vector2f edge(branch.direction.x * 24.f, branch.direction.y * 24.f);
					const sf::Vertex link[] = {{center - step + edge, accent}, {center - edge, accent}};
					target.draw(link, 2, sf::Lines);
					node(center, branch.icon, rank >= n, selectedBranch == i && tier == n);
				}
			}
			node(origin, {0b00100, 0b01110, 0b11011, 0b01110, 0b00100}, false, selectedBranch < 0);

			const float panelTop = size.y - 180.f;
			panel(origin.x - 320.f, panelTop, 64, 6);
			if (selectedBranch < 0)
			{
				text(translate(L"Origin", L"Начало"), origin.x, panelTop + 19, 20, gold);
				text(translate(L"Enter: reset all skills and get your points back.", L"Enter: сбросить навыки и вернуть очки."),
					origin.x, panelTop + 51, 17, ink);
			}
			else
			{
				const auto& branch = branches[selectedBranch];
				const int rank = hero.upgradeRank(upgrade(selectedBranch));
				text(translate(branch.name, branch.localizedName) + std::wstring(L"  ") + std::to_wstring(tier),
					origin.x, panelTop + 19, 20, gold);
				text(translate(branch.details[tier - 1], branch.localizedDetails[tier - 1]),
					origin.x, panelTop + 42, 18, ink);
				const auto* action = rank >= tier ? translate(L"Purchased", L"Куплено")
					: translate(L"Enter: spend 1 point", L"Enter: потратить 1 очко");
				text(action, origin.x, panelTop + 73, 16, ink);
			}
			text(translate(L"Arrows: navigate    Esc: close", L"Стрелки: выбрать узел    Esc: закрыть"),
				origin.x, size.y - 35.f, 16, accent);

			if (confirmReset)
			{
				box({}, size, sf::Color(0, 0, 0, 145));
				panel(origin.x - 230.f, origin.y - 70.f, 46, 7);
				text(translate(L"Reset all skills?", L"Сбросить все навыки?"), origin.x, origin.y - 43, 23, ink);
				text(translate(L"Your spent points will be returned.", L"Потраченные очки вернутся."), origin.x, origin.y - 6, 17, ink);
				text(resetSelected ? translate(L"Cancel       [ Reset ]", L"Отмена       [ Сбросить ]")
					: translate(L"[ Cancel ]       Reset", L"[ Отмена ]       Сбросить"), origin.x, origin.y + 32, 19, accent);
			}
		}

	private:
		static ActorPlayer::Upgrade upgrade(int branch) { return static_cast<ActorPlayer::Upgrade>(branch); }
		ActorPlayer& hero;
		int selectedBranch = -1;
		int tier = 0;
		bool confirmReset = false;
		bool resetSelected = false;
	};
}

Play::Play(int slot, bool resume)
	: slot(slot)
	, world(resume ? slot : 0)
	, visitedDepthCount(world.getVisitedDepthCount())
{
	WorldSave::setActiveSlot(slot);
	updateCamera(sf::Time::Zero);
	getLog().clear();
	if (!resume)
	{
		BloomEffect::hallucination = false;
		bannerDepth = world.getDepth();
		biomeBanner = sf::seconds(2.2f);
		message(L"hello, {0}.  Welcome to the Dungeon of Doom.", { Word(L"adventurer", sf::Color::White) });
	}
	saveProgress();
}

bool Play::saveProgress()
{
	if (world.isCombatTest())
		world.stopCombatTest();
	if (world.getPlayerActor().isDead())
	{
		if (WorldSave::erase(slot))
			return true;
		message(translate(L"Could not delete this world.", L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0443\u0434\u0430\u043b\u0438\u0442\u044c \u043c\u0438\u0440."));
		return false;
	}
	if (WorldSave::write(slot, world))
		return true;
	message(translate(L"Could not save this world.", L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u043c\u0438\u0440."));
	return false;
}

void Play::toggleDeveloperScreen()
{
	if (world.isTurnAnimating())
		return;
	world.getPlayerActor().setRunning(false);
	openDeveloperScreen(true, !world.getPlayerActor().isDead());
}


void Play::openDeveloperScreen(bool hasWorld, bool mapAvailable)
{
	stack->pushState(std::make_unique<DeveloperScreen>(hasWorld, mapAvailable));
}

void Play::handleKeyboard(sf::Keyboard::Key key)
{
	key = Controls::canonical(key);
	ActorPlayer& actor = world.getPlayerActor();

	if (actor.isDead() || world.isTurnAnimating())
		return;

	actor.setRunning(false);

	if (key == sf::Keyboard::Escape)
	{
		playSound(SoundID::MenuSelect);
		saveProgress();
		stack->pushState(std::make_unique<Title>(Title::Screen::Pause));
		return;
	}

	if (key == sf::Keyboard::O)
	{
		playSound(SoundID::MenuSelect);
		stack->pushState(std::make_unique<UpgradeTree>(actor));
		return;
	}

	if (actor.hasFlag(Actor::NoCommand) || actor.hasFlag(Actor::IsImmobilized))
	{
		world.handleKeyboard(key);
		return;
	}

	switch (key)
	{
	case sf::Keyboard::F1:
		playSound(SoundID::MenuSelect);
		stack->pushState(std::make_unique<Help>());
		break;

	case sf::Keyboard::Slash:
		if (sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::RShift))
			stack->pushState(std::make_unique<Help>());
		break;

	case sf::Keyboard::E:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
		stack->pushState(std::make_unique<Inventory>(actor));
		break;

	case sf::Keyboard::A:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Apply));
		break;

	case sf::Keyboard::D:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Drop));
		break;

	case sf::Keyboard::B:
	{
		Item* bomb = actor.thrownBomb;
		if (!bomb)
		{
			auto found = std::find_if(actor.pack.begin(), actor.pack.end(),
				[](const auto& item) { return item->isSmallBomb(); });
			if (found == actor.pack.end())
				found = std::find_if(actor.pack.begin(), actor.pack.end(),
					[](const auto& item) { return item->isBomb(); });
			if (found != actor.pack.end())
				bomb = found->get();
		}
		if (bomb)
			std::make_unique<ThrowAction>(*bomb)->perform(actor);
		else
			message(translate(L"No bombs left.", L"\u0411\u043e\u043c\u0431\u044b \u0437\u0430\u043a\u043e\u043d\u0447\u0438\u043b\u0438\u0441\u044c."));
		return;
	}

	case sf::Keyboard::F:
		if (!actor.isDead() && actor.thrownItem)
			std::make_unique<ThrowAction>(*actor.thrownItem)->perform(actor);
		// else
			// message(L"You don't have anything appropriate", Color::White);
		break;

	case sf::Keyboard::T:
		if (!actor.isDead())
			stack->pushState(std::make_unique<Inventory>(actor, Inventory::Throw));
		break;
	}

	world.handleKeyboard(key);
}

void Play::update(sf::Time dt)
{
	const int pending = world.getPendingIdentification();
	if (pending >= Inventory::IdPotion && !world.getPlayerActor().isDead() && !world.isTurnAnimating())
	{
		stack->pushState(std::make_unique<Inventory>(world.getPlayerActor(),
			static_cast<Inventory::Mode>(pending)));
		return;
	}

	world.update(dt);
	updateCamera(dt);
	const int points = world.getPlayerActor().upgradePoints();
	upgradeHintPhase = points > previousUpgradePoints ? 0.f : std::fmod(upgradeHintPhase + dt.asSeconds(), 1.4f);
	previousUpgradePoints = points;
	biomeBanner = std::max(sf::Time::Zero, biomeBanner - dt);
	const auto count = world.getVisitedDepthCount();
	const int depth = world.getDepth();
	if (depth != bannerDepth)
		biomeBanner = sf::Time::Zero;
	if (count > visitedDepthCount)
	{
		message(depth % 5 == 0
			? translate(L"Darkness breathes behind you.", L"Тьма дышит за спиной.")
			: translate(L"The darkness deepens.", L"Тьма становится гуще."), sf::Color(210, 158, 133));
		if (Level::biomeIndex(depth) != Level::biomeIndex(depth - 1))
		{
			bannerDepth = depth;
			biomeBanner = sf::seconds(2.2f);
		}
	}
	visitedDepthCount = count;
	if (!gameOverShown && world.getPlayerActor().isDead() && !world.isTurnAnimating())
	{
		gameOverShown = true;
		playSound(SoundID::HeroDeath);
		saveProgress();
		stack->pushState(std::make_unique<Title>(Title::Screen::GameOver));
	}
}

void Play::drawOverlay(sf::RenderTarget& target)
{
	if (biomeBanner > sf::Time::Zero)
		getStatus().drawBiome(target, bannerDepth);
	const int points = world.getPlayerActor().upgradePoints();
	if (points > 0 && !world.getPlayerActor().isDead() && upgradeHintPhase < 0.9f)
		getStatus().drawUpgradeHint(target, points, Controls::name(Controls::assigned(Controls::actions.size() - 1)));
}

void Play::drawBefore()
{
	if (!world.isCombatTest())
		world.draw(*console);
}

sf::Vector2f Play::visibleCells() const
{
	return sf::Vector2f(console->getSize()) * cameraScale;
}

void Play::updateCamera(sf::Time dt)
{
	const auto& level = world.getLevel();
	const auto position = world.getPlayerActor().getPosition();
	const auto tile = level.at(position).type;
	const bool inPassage = tile == Tile::Corridor || tile == Tile::Door;
	const float targetScale = inPassage ? 0.54f : 0.65f;
	const float blend = 1.f - std::exp(-8.f * dt.asSeconds());
	const bool floorChanged = cameraDepth != world.getDepth();
	cameraScale = floorChanged ? targetScale : cameraScale + (targetScale - cameraScale) * blend;

	const auto half = visibleCells() / 2.f;
	const auto hero = world.visualPosition(world.getPlayerActor()) + sf::Vector2f(0.5f, 0.5f);
	const auto room = level.roomAt(position);
	auto target = hero;
	if (room.width > 0 && !inPassage)
	{
		const sf::Vector2f middle(room.left + room.width / 2.f, room.top + room.height / 2.f);
		target = middle + (hero - middle) * 0.35f;
		const auto frameRoom = [](float focus, float roomCenter, float size, float halfView, float player)
		{
			const float slack = halfView - size / 2.f - 1.f;
			if (slack < 0.f)
				return player;
			return std::clamp(focus, roomCenter - slack, roomCenter + slack);
		};
		target.x = frameRoom(target.x, middle.x, static_cast<float>(room.width), half.x, hero.x);
		target.y = frameRoom(target.y, middle.y, static_cast<float>(room.height), half.y, hero.y);
	}
	const auto bound = [&](sf::Vector2f center)
	{
		const auto axis = [](float focus, float halfView, int size)
		{
			const float middle = size / 2.f;
			const float margin = std::min(halfView, middle);
			return std::clamp(focus, margin, size - margin);
		};
		return sf::Vector2f(axis(center.x, half.x, level.width), axis(center.y, half.y, level.height));
	};
	target = bound(target);
	if (floorChanged)
	{
		cameraDepth = world.getDepth();
		cameraCenter = target;
	}
	else
	{
		cameraCenter += (target - cameraCenter) * blend;
		cameraCenter.x = std::clamp(cameraCenter.x, hero.x - half.x + 2.f, hero.x + half.x - 2.f);
		cameraCenter.y = std::clamp(cameraCenter.y, hero.y - half.y + 2.f, hero.y + half.y - 2.f);
		cameraCenter = bound(cameraCenter);
	}
}

void Play::drawScene(sf::RenderTarget& target)
{
	if (world.isCombatTest())
		return;
	const auto ui = target.getView();
	auto viewport = ui.getViewport();
	const auto tile = console->getTileSize();
	const float sceneHeight = ui.getSize().y;
	viewport.top += viewport.height * console->getPosition().y / sceneHeight;
	viewport.height *= console->getSize().y * tile.y / sceneHeight;
	const auto cells = visibleCells();
	const sf::Vector2f center(cameraCenter.x * tile.x, cameraCenter.y * tile.y);
	sf::View view(center + world.damageShakeOffset(), {cells.x * tile.x, cells.y * tile.y});
	view.setViewport(viewport);
	target.setView(view);
	target.draw(world.getMapConsole());
	target.setView(ui);
}
