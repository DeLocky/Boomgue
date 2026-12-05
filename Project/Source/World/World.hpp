#pragma once

#include "Level.hpp"
#include "../Game/Player.hpp"
#include "../Game/Console.hpp"
#include "../Map/Dungeon.hpp"
#include "../Fov/Fov.hpp"
#include "../Utility/Rng.hpp"
#include "../States/State.hpp"

#include <SFML/Window/Keyboard.hpp>
#include <SFML/System/Time.hpp>
#include <optional>
#include <functional>

class Console;
class Status;
class ActorPlayer;

class World : public GameObject
{
	friend class WorldSave;
public:
	explicit World(int loadSlot = 0, bool testOnly = false);
	~World();
	const Console& getMapConsole() const { return console; }
	Console& getMapConsole() { return console; }

	void handleKeyboard(sf::Keyboard::Key key);
	void update(sf::Time dt);
	void draw(Console& interface);

	struct FloorPreview
	{
		int depth;
		sf::Vector2i size;
		std::wstring cells;
		bool generated;
		int generationGuide;
		int secondaryGuide;
		std::vector<sf::IntRect> generationBands;
		std::vector<sf::IntRect> generationFrames;
		int guideStyle;
		int turnedGuide;
	};
	class FloorPreviewLoader
	{
	public:
		explicit FloorPreviewLoader(const World& world);
		std::optional<FloorPreview> next();

	private:
		const World& world;
		Rng rng;
		Dungeon generator;
		std::mt19937 randomStream;
		int itemGroup;
		int nextDepth;
	};
	int getDepth() const;
	std::size_t getVisitedDepthCount() const { return levels.size(); }
	Level& getLevel() const;
	ActorPlayer& getPlayerActor() const;

	bool isVisible(const Actor& actor) const;
	bool isVisible(const Item& item) const;

	void ascend();
	bool descend();

	void aggravate();

	static constexpr int combatTestDepth = 12;
	static constexpr int damageFreeHeroLevel = -1;
	static constexpr int maxCombatTestHeroLevel = 21;
	struct TestItem
	{
		ItemType type;
		int which;
		std::wstring name() const;
		std::wstring stats() const;
	};
	static const std::vector<TestItem> testItems;
	static const std::array<Actor::Flags, 6> testEffectFlags;
	using TestEffectDurations = std::array<std::array<int, 6>, 27>;
	void startCombatTest(const std::array<int, 26>& enemies, int heroLevel = 1, int harmlessSnakes = 0,
		const std::vector<int>& items = {}, const TestEffectDurations& effects = {});
	void stopCombatTest();
	bool isCombatTest() const { return static_cast<bool>(combatTest); }
	bool isDamageFreeTest() const;
	int testPlayerDamage(int damage) const { return isDamageFreeTest() ? 0 : damage; }
	int testDamage() const;
	int testLastDamage() const;
	int testDamageDealt() const;
	int testLastDamageDealt() const;
	int testTurns() const;
	wchar_t testDamageSource() const;
	void recordTestDamage(int points, bool dealt = false);
	void noteHit(const Actor& attacker, const Actor& target);
	void animateAttack(const Actor& attacker, sf::Vector2i target, sf::Time duration = sf::Time::Zero);
	void animateEmuMiss(Actor& emu, sf::Vector2i destination, sf::Vector2i peckDirection);
	void resolveEmuCollision(Actor& emu, sf::Vector2i landing, Actor* bystander);
	void startCentaurCombo(const Actor& attacker, std::function<void(int, sf::Time)> strike, std::function<void()> recover);
	bool shouldDelayEnemyAttack(const Actor* attacker = nullptr) const;
	void delayEnemyAttack(std::function<void()> attack);
	bool continueDelayedEnemyAttack(std::function<void()> continuation);
	void movePlayerStep(sf::Vector2i destination);
	bool hearsPlayerStep(sf::Vector2i position) const;
	void moveAnimated(Actor& actor, sf::Vector2i destination, std::optional<sf::Vector2f> arcCenter = {});
	sf::Vector2f visualPosition(const Actor& actor) const;
	enum class ChargeKind { Unicorn, Centaur, SnakeEscape };
	void beginSnakeEscape(Actor& actor, Direction roll, Direction jump, int jumpSteps);
	void beginCharge(Actor& actor, Direction direction, int steps, sf::Vector2i aim, ChargeKind kind);
	void animateHeroDamage();
	void animateRattle();
	sf::Vector2f damageShakeOffset() const;
	static wchar_t arrowGlyph(sf::Vector2i direction);
	void fireArrow(std::vector<sf::Vector2i> path, const Actor& shooter, sf::Vector2i direction, int damage);
	bool isArrowFlying() const { return !arrows.empty(); }
	bool isTurnAnimating() const { return enemyPhase || isArrowFlying() || !motions.empty() || centaurCombo || attackTime > sf::Time::Zero; }
	static bool isWaitOrMove(sf::Keyboard::Key key);

	void endPlayerTurn();
	void updateStatus();
	void setPendingIdentification(int mode) { pendingIdentification = mode; }
	int getPendingIdentification() const { return pendingIdentification; }

	// Fov
	void computeFov();
	void reloadFov();
	void setFovRange(float range);
	float getFovRange() const;
	void resetFovRange();

private:
	Console console;
	Rng rng;

	// Level
	Dungeon dungeonGenerator;
	std::vector<Level::Ptr> levels;
	Level* currentLevel = nullptr;
	std::size_t currentDepth = 1;

	// Fov
	Fov fov;
	float fovRange = 0.f;

	// Player
	Player player;
	ActorPlayer* playerActor = nullptr;

	//
	bool debugDraw = false;
	int wanderTime = 0;
	int pendingIdentification = -1;
	sf::Time commandTime;
	struct CombatTest;
	std::unique_ptr<CombatTest> combatTest;
	struct Arrow
	{
		std::vector<sf::Vector2i> path;
		wchar_t glyph;
		sf::Time elapsed;
		sf::Vector2i source;
		int damage;
		int level;
		std::size_t nextCell = 0;
	};
	std::vector<Arrow> arrows;
	std::vector<Actor*> enemyOrder;
	struct PlayerMovement
	{
		int movesUsed = 0;
		bool moved = false;
		std::vector<sf::Vector2i> audibleCells;
	};
	PlayerMovement playerMovement;
	bool enemyPhase = false;
	bool enemyAttackStarted = false;
	sf::Time enemyAttackDelay;
	std::function<void()> delayedEnemyAttack;
	const Actor* attackingActor = nullptr;
	sf::Vector2f attackDirection;
	sf::Time attackTime;
	sf::Time attackAnimationDuration;
	struct CentaurCombo
	{
		const Actor* attacker;
		std::function<void(int, sf::Time)> strike;
		std::function<void()> recover;
		int nextStrike = 0;
		sf::Time untilNext;
	};
	std::optional<CentaurCombo> centaurCombo;
	sf::Time damageShakeTime;
	sf::Time rattleDelay;
	float rattlePhase = 0.f;
	float sleepPhase = 0.f;
	float flightPhase = 0.f;
	enum class MotionStyle { Step, SnakeStep, Roll, EscapeDash, EmuMiss };
	struct Motion
	{
		const Actor* actor;
		sf::Vector2i from, to;
		sf::Time remaining, duration;
		std::optional<sf::Vector2f> arcCenter;
		MotionStyle style;
		sf::Vector2i offsetDirection;
		std::optional<sf::Vector2i> via;
	};
	std::vector<Motion> motions;
	struct Charge
	{
		Actor* attacker;
		Direction direction;
		int steps;
		sf::Vector2i aim;
		ChargeKind kind;
	};
	std::optional<Charge> charge;

	void advanceEnemyPhase();
	void advanceCentaurCombo(sf::Time dt);
	void finishEnemyAction(Actor& monster, sf::Vector2i before);
	void advanceCharge();
	void recordMotion(Actor& actor, sf::Vector2i from, std::optional<sf::Vector2f> arcCenter = {},
		MotionStyle style = MotionStyle::Step, sf::Vector2i offsetDirection = {});
	void finishPlayerTurn();
	void clearTurnAnimations();
};
