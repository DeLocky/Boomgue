#pragma once

#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/RectangleShape.hpp>

#include <SFML/System/Time.hpp>

#include <array>
#include <vector>

class ActorPlayer;

class Status : public sf::Drawable, public sf::Transformable
{
public:
	enum Type
	{
		HitPoints,
		Strength,
		Armor,
		Noise,
		Speed,
		Level,
		Depth,
		TypeCount
	};

public:
	Status(int width, int height, const sf::Font& font, int fontSize, const sf::Vector2f& tileSize);

	void setState(const std::wstring& str, const sf::Color& color);
	void setStats(const ActorPlayer& actor, bool damageFreeTest = false);
	void setDepth(int depth);
	void clear();
	void setRegenerationPending(bool pending) { regenerationPending = pending; }
	void setHp(int hp, int maxHp, bool natural = false);
	bool update(sf::Time dt);
	static constexpr int TopInset = 10;
	static constexpr int EffectsWidth = 19;
	void drawDamageEdges(sf::RenderTarget& target) const;
	void drawExperience(sf::RenderTarget& target) const;
	void drawUpgradeHint(sf::RenderTarget& target, int points, const std::wstring& key) const;
	void drawBiome(sf::RenderTarget& target, int depth) const;

private:
	void setValue(Type row, const std::wstring& label, const std::wstring& value);
	void setStr(int str, int maxStr, int arm);
	void setExp(int lvl, int exp);

private:
	void draw(sf::RenderTarget& target, sf::RenderStates states) const override;

private:
	sf::Vector2i size;
	sf::Vector2f tileSize;

	float hpProgress = 0.f;
	float hpTrail = 0.f;
	float visibleHp = 0.f;
	float damagePulse = 0.f;
	float damageHold = 0.f;
	float hitStrength = 0.f;
	float lowHealthPhase = 0.f;
	float healFlash = 0.f;
	float shakeTime = 0.f;
	float shakeAmplitude = 0.f;
	float previewTime = 0.f;
	bool regenerationPending = false;
	int lastHp = 0;
	double experienceTarget = 0.;
	double displayedExperience = 0.;
	double experienceStart = 0.;
	double experienceTime = 0.;
	double brickPause = 0.;
	double addedBrick = 0.;
	static constexpr double brickPauseDuration = 0.085;
	int displayedBricks = 0;
	double experienceDuration = 1.;
	int lastExp = 0;
	bool active = false;
	sf::Text hunger;
	std::vector<const wchar_t*> effects;
	sf::RectangleShape hpBar;
	std::array<sf::Text, TypeCount> values;
	std::array<sf::Text, TypeCount> texts;
};
