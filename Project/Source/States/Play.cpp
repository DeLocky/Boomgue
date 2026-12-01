#include "Play.hpp"
#include "Help.hpp"
#include "Inventory.hpp"
#include "Title.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/WorldSave.hpp"
#include "../Game/Status.hpp"
#include "../Game/Controls.hpp"
#include "../Graphics/BloomEffect.hpp"
#include "../World/ActorPlayer.hpp"
#include "../Action/ItemAction.hpp"
#include "../Utility/Language.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <algorithm>
#include <cmath>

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
	, world(*console, resume ? slot : 0)
	, visitedDepthCount(world.getVisitedDepthCount())
{
	WorldSave::setActiveSlot(slot);
	getLog().clear();
	if (!resume)
	{
		BloomEffect::hallucination = false;
		message(L"hello, {0}.  Welcome to the Dungeon of Doom.", { Word(L"adventurer", sf::Color::White) });
	}
	saveProgress();
}

bool Play::saveProgress()
{
	if (WorldSave::write(slot, world))
		return true;
	message(translate(L"Could not save this world.", L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u043c\u0438\u0440."));
	return false;
}

void Play::handleKeyboard(sf::Keyboard::Key key)
{
	key = Controls::canonical(key);
	ActorPlayer& actor = world.getPlayerActor();

	if (actor.isDead())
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

	if (actor.hasFlag(Actor::NoCommand))
	{
		if (key == sf::Keyboard::Z || key == sf::Keyboard::Period || key == sf::Keyboard::Numpad5 || key == sf::Keyboard::Delete)
		{
			playSound(SoundID::Tick);
			world.endPlayerTurn();
		}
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
	if (pending >= Inventory::IdPotion && !world.getPlayerActor().isDead())
	{
		stack->pushState(std::make_unique<Inventory>(world.getPlayerActor(),
			static_cast<Inventory::Mode>(pending)));
		return;
	}

	world.update(dt);
	const int points = world.getPlayerActor().upgradePoints();
	upgradeHintPhase = points > previousUpgradePoints ? 0.f : std::fmod(upgradeHintPhase + dt.asSeconds(), 1.4f);
	previousUpgradePoints = points;
	descentBanner = std::max(sf::Time::Zero, descentBanner - dt);
	const auto count = world.getVisitedDepthCount();
	if (count > visitedDepthCount)
	{
		bannerDepth = world.getDepth();
		descentBanner = sf::seconds(2.2f);
	}
	visitedDepthCount = count;
	if (world.getDepth() != bannerDepth)
		descentBanner = sf::Time::Zero;
	if (!gameOverShown && world.getPlayerActor().isDead())
	{
		gameOverShown = true;
		playSound(SoundID::HeroDeath);
		saveProgress();
		stack->pushState(std::make_unique<Title>(Title::Screen::GameOver));
	}
}

void Play::drawOverlay(sf::RenderTarget& target)
{
	if (descentBanner > sf::Time::Zero)
		getStatus().drawDescent(target, bannerDepth);
	const int points = world.getPlayerActor().upgradePoints();
	if (points > 0 && !world.getPlayerActor().isDead() && upgradeHintPhase < 0.9f)
		getStatus().drawUpgradeHint(target, points, Controls::name(Controls::assigned(Controls::actions.size() - 1)));
}

void Play::drawBefore()
{
	world.draw();
}
