#include "Status.hpp"
#include "../Utility/Language.hpp"
#include "../World/ActorPlayer.hpp"
#include "../World/Level.hpp"
#include "../Graphics/Color.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>

#include <algorithm>
#include <cmath>

Status::Status(int width, int height, const sf::Font& font, int fontSize, const sf::Vector2f& tileSize)
	: size(width, height)
	, tileSize(tileSize)
{
	const auto bounds = sf::Text(L'A', font, fontSize).getLocalBounds();
	const float originY = std::floor((2.f * bounds.top + bounds.height - tileSize.y) / 2.f);
	hpBar.setFillColor(Color::Blood);

	for (std::size_t i = 0; i < texts.size(); ++i)
	{
		texts[i].setFont(font);
		texts[i].setCharacterSize(fontSize);
		texts[i].setPosition(tileSize.x * 0.5f, tileSize.y * i);
		texts[i].setOrigin(0.f, originY);
	}
	values = texts;
	hunger = texts[HitPoints];
}

void Status::setState(const std::wstring& str, const sf::Color& color)
{
	if (str == L"Faint")
		hunger.setString(translate(L"Faint", L"\u041e\u0431\u043c\u043e\u0440\u043e\u043a"));
	else if (str == L"Weak")
		hunger.setString(translate(L"Weak", L"\u0421\u043b\u0430\u0431\u043e\u0441\u0442\u044c"));
	else if (str == L"Hungry")
		hunger.setString(translate(L"Hungry", L"\u0413\u043e\u043b\u043e\u0434"));
	else
		hunger.setString(str);
	hunger.setFillColor(color);
}

void Status::setStats(const ActorPlayer& actor, bool damageFreeTest)
{
	setHp(actor.getHp(), actor.getMaxHp());
	setStr(actor.getStr(), actor.getMaxStr(), actor.getArmor());
	setValue(Noise, translate(L"Noise", L"\u0428\u0443\u043c"), std::to_wstring(actor.getNoise()));
	setValue(Speed, translate(L"Speed", L"\u0421\u043a\u043e\u0440\u043e\u0441\u0442\u044c"), std::to_wstring(actor.getSpeed()));
	setExp(damageFreeTest ? 1 : actor.getLevel(), damageFreeTest ? 0 : actor.getExp());
	if (damageFreeTest)
		setValue(Level, translate(L"Level", L"Уровень"), L"-1");
	active = true;

	effects.clear();
	const auto add = [&](Actor::Flags flag, const wchar_t* en, const wchar_t* ru)
	{
		if (actor.hasFlag(flag))
			effects.push_back(translate(en, ru));
	};
	add(Actor::NoCommand, L"Unable to act", L"\u0411\u0435\u0437\u0434\u0435\u0439\u0441\u0442\u0432\u0438\u0435");
	add(Actor::NoMove, L"Trapped", L"\u0412 \u043b\u043e\u0432\u0443\u0448\u043a\u0435");
	add(Actor::IsImmobilized, L"Immobilized", L"Обездвиживание");
	add(Actor::IsHeld, L"Held", L"\u0423\u0434\u0435\u0440\u0436\u0430\u043d\u0438\u0435");
	add(Actor::IsConfused, L"Confused", L"\u0417\u0430\u043c\u0435\u0448\u0430\u0442\u0435\u043b\u044c\u0441\u0442\u0432\u043e");
	add(Actor::IsBlind, L"Blind", L"\u0421\u043b\u0435\u043f\u043e\u0442\u0430");
	add(Actor::IsHallucinating, L"Hallucinating", L"\u0413\u0430\u043b\u043b\u044e\u0446\u0438\u043d\u0430\u0446\u0438\u0438");
	add(Actor::IsHasted, L"Haste", L"\u0423\u0441\u043a\u043e\u0440\u0435\u043d\u0438\u0435");
	add(Actor::IsSlowed, L"Slow", L"\u0417\u0430\u043c\u0435\u0434\u043b\u0435\u043d\u0438\u0435");
	add(Actor::IsLevitating, L"Levitation", L"\u041b\u0435\u0432\u0438\u0442\u0430\u0446\u0438\u044f");
	add(Actor::SeeMonster, L"Detect monsters", L"\u0427\u0443\u0442\u044c\u0451 \u043d\u0430 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432");
	add(Actor::CanSee, L"See invisible", L"\u0412\u0438\u0434\u0438\u0442 \u043d\u0435\u0432\u0438\u0434\u0438\u043c\u043e\u0435");
	add(Actor::CanConfuse, L"Glowing hands", L"\u0421\u0432\u0435\u0442\u044f\u0449\u0438\u0435\u0441\u044f \u0440\u0443\u043a\u0438");
}

void Status::setValue(Type row, const std::wstring& label, const std::wstring& value)
{
	texts[row].setString(label);
	auto& number = values[row];
	number.setString(value);
	const auto bounds = number.getLocalBounds();
	number.setPosition(size.x * tileSize.x - bounds.left - bounds.width, texts[row].getPosition().y);
}

void Status::setDepth(int depth)
{
	setValue(Depth, translate(L"Floor ", L"\u042d\u0442\u0430\u0436 "), std::to_wstring(depth));
}

void Status::clear()
{
	active = false;
	effects.clear();
	hunger.setString(L"");
}

void Status::setHp(int hp, int maxHp, bool natural)
{
	const float progress = maxHp > 0 ? std::clamp(static_cast<float>(hp) / maxHp, 0.f, 1.f) : 0.f;
	if (!active)
	{
		visibleHp = hpTrail = progress;
		damagePulse = damageHold = lowHealthPhase = 0.f;
		healFlash = shakeTime = previewTime = 0.f;
	}
	else if (hp < lastHp)
	{
		hpTrail = std::max(hpTrail, visibleHp);
		visibleHp = progress;
		healFlash = previewTime = 0.f;
		shakeTime = 0.f;
		hitStrength = std::clamp(static_cast<float>(lastHp - hp) / std::max(1, maxHp), 0.f, 1.f);
		damagePulse = 1.f;
		damageHold = 0.16f;
	}
	else if (hp > lastHp)
	{
		previewTime = 0.f;
		if (natural)
		{
			visibleHp = std::min(progress, visibleHp + std::max(0.f, progress - hpProgress));
			shakeTime = 0.22f;
			shakeAmplitude = 1.4f;
		}
		else
			healFlash = 0.13f;
		hpTrail = visibleHp;
	}
	lastHp = hp;
	hpProgress = progress;
	hpBar.setSize({visibleHp * size.x * tileSize.x, tileSize.y});
	if (hp <= 0)
	{
		texts[HitPoints].setString(translate(L"Dead", L"\u0413\u0438\u0431\u0435\u043b\u044c"));
		texts[HitPoints].setFillColor(Color::Blood);
	}
	else
	{
		texts[HitPoints].setString(translate(L"HP ", L"\u041e\u0417 ") + std::to_wstring(hp) + L"/" + std::to_wstring(maxHp));
		texts[HitPoints].setFillColor(sf::Color::White);
	}
}

void Status::setStr(int str, int maxStr, int arm)
{
	auto strength = std::to_wstring(str);
	if (str != maxStr)
		strength += L"/" + std::to_wstring(maxStr);
	setValue(Strength, translate(L"Strength", L"\u0421\u0438\u043b\u0430"), strength);
	setValue(Armor, translate(L"Armor ", L"\u0411\u0440\u043e\u043d\u044f "), std::to_wstring(10 - arm));
}

void Status::setExp(int lvl, int exp)
{
	const int floor = Actor::experienceTarget(lvl - 1);
	const int target = Actor::experienceTarget(lvl);
	const double fraction = target > floor
		? std::clamp(static_cast<double>(exp - floor) / (target - floor), 0., 1.)
		: 1.;
	const double next = lvl - 1 + fraction;
	if (!active)
	{
		displayedExperience = next;
		addedBrick = brickPause = 0.;
	}
	if (next != experienceTarget || !active)
	{
		experienceStart = displayedExperience;
		experienceTarget = next;
		experienceTime = 0.;
		displayedBricks = 0;
		experienceDuration = 2. * std::clamp(0.55 + 0.12 * std::log1p(std::abs(double(exp) - lastExp)), 0.55, 1.8);
	}
	lastExp = exp;
	setValue(Level, translate(L"Level ", L"\u0423\u0440\u043e\u0432\u0435\u043d\u044c "), std::to_wstring(lvl));
}

bool Status::update(sf::Time dt)
{
	if (!active)
		return false;

	const float seconds = dt.asSeconds();
	const float fadeTime = std::max(0.f, seconds - damageHold);
	damageHold = std::max(0.f, damageHold - seconds);
	damagePulse = std::max(0.f, damagePulse - fadeTime / 0.45f);
	lowHealthPhase = std::fmod(lowHealthPhase + seconds, 1.6f);
	const float decay = std::exp(-4.f * seconds);
	// Keep the final pixels moving when the exponential tail becomes very slow.
	const float finish = 0.018f * seconds;
	previewTime = regenerationPending ? std::fmod(previewTime + seconds, 0.95f) : 0.f;
	hpTrail = hpProgress + std::max(0.f, (hpTrail - hpProgress) * decay - finish);
	const float gap = visibleHp - hpProgress;
	visibleHp = hpProgress + std::copysign(std::max(0.f, std::abs(gap) * decay - finish), gap);
	if (std::abs(visibleHp - hpProgress) < 0.001f)
		visibleHp = hpProgress;
	if (hpTrail - hpProgress < 0.001f)
		hpTrail = hpProgress;
	healFlash = std::max(0.f, healFlash - seconds);
	shakeTime = std::max(0.f, shakeTime - seconds);
	hpBar.setFillColor(healFlash > 0.f ? sf::Color(112, 183, 124) : Color::Blood);
	hpBar.setSize({visibleHp * size.x * tileSize.x, tileSize.y});

	brickPause = std::max(0., brickPause - seconds);
	if (brickPause > 0. || displayedExperience == experienceTarget)
		return false;
	experienceTime = std::min(experienceDuration, experienceTime + seconds);
	const double t = experienceTime / experienceDuration;
	// Exponential acceleration for the first 62%, followed by a matching slowdown.
	constexpr double peak = 0.62;
	const auto ramp = [](double x) { return std::expm1(3.2 * x) / std::expm1(3.2); };
	const double eased = t < peak ? peak * ramp(t / peak)
		: 1. - (1. - peak) * ramp((1. - t) / (1. - peak));
	// Short awards land in one or a few chunks; large awards retain a visible rhythm.
	const double distance = std::abs(experienceTarget - experienceStart);
	const int chunks = std::clamp(static_cast<int>(std::ceil(distance * 48.)), 1, 28);
	const int due = t >= 1. ? chunks : static_cast<int>(std::floor(eased * chunks + 0.35));
	if (displayedBricks < due)
	{
		++displayedBricks;
		brickPause = brickPauseDuration;
		const double previous = displayedExperience;
		displayedExperience = displayedBricks == chunks ? experienceTarget
			: experienceStart + (experienceTarget - experienceStart) * displayedBricks / chunks;
		addedBrick = std::max(0., displayedExperience - previous);
		return addedBrick > 0.;
	}
	return false;
}

void Status::draw(sf::RenderTarget& target, sf::RenderStates states) const
{
	if (!active)
		return;
	states.transform *= getTransform();

	sf::RectangleShape hpTrack({size.x * tileSize.x, tileSize.y});
	hpTrack.setFillColor(sf::Color(56, 23, 30));
	auto hpStates = states;
	const float phase = shakeTime / 0.22f;
	hpStates.transform.translate(std::round(shakeAmplitude * phase * std::sin(12.56637f * phase)), 0.f);
	auto barStates = hpStates;
	const float fillWidth = hpBar.getSize().x;
	if (regenerationPending && previewTime < 0.18f && fillWidth > 0.f)
	{
		const float offset = std::min(1.f, fillWidth * 0.25f) * std::sin(6.283185f * previewTime / 0.18f);
		barStates.transform.scale(1.f + offset / fillWidth, 1.f);
	}
	target.draw(hpTrack, states);
	const float barWidth = size.x * tileSize.x;
	if (hpTrail > hpProgress)
	{
		sf::RectangleShape damage({(hpTrail - hpProgress) * barWidth, tileSize.y});
		damage.setPosition(hpProgress * barWidth, 0.f);
		damage.setFillColor(sf::Color(156, 147, 148));
		target.draw(damage, states);
	}
	target.draw(hpBar, barStates);
	target.draw(texts[HitPoints], states);
	for (int row = Strength; row < TypeCount; ++row)
		target.draw(texts[row], states);

	for (int row = Strength; row < TypeCount; ++row)
		target.draw(values[row], states);

	const float effectsLeft = target.getView().getSize().x - EffectsWidth * tileSize.x;
	auto label = hunger;
	const bool hungry = !hunger.getString().isEmpty();
	const auto lineCount = effects.size() + (hungry ? 2 : 1);
	const float spacing = std::min(tileSize.y, size.y * tileSize.y / lineCount);
	label.setCharacterSize(std::min(hunger.getCharacterSize(), static_cast<unsigned int>(spacing)));
	float y = 0.f;
	const auto drawLabel = [&](const sf::String& value, const sf::Color& color)
	{
		label.setString(value);
		label.setFillColor(color);
		label.setPosition(effectsLeft, y);
		target.draw(label, states);
		y += spacing;
	};
	drawLabel(translate(L"Effects", L"\u042d\u0444\u0444\u0435\u043a\u0442\u044b"), sf::Color(216, 180, 118));
	if (hungry)
		drawLabel(hunger.getString(), hunger.getFillColor());
	for (const auto* effect : effects)
		drawLabel(effect, sf::Color::White);
}

void Status::drawDamageEdges(sf::RenderTarget& target) const
{
	if (!active)
		return;
	const float warning = hpProgress > 0.f && hpProgress <= 0.25f ? 38.f + 19.f * std::cos(3.926991f * lowHealthPhase) : 0.f;
	const auto alpha = static_cast<sf::Uint8>(warning + (20.f + 145.f * hitStrength) * damagePulse);
	if (!alpha)
		return;
	const auto size = target.getView().getSize();
	const float inset = std::min(size.x, size.y) * std::max(warning > 0.f ? 0.065f : 0.f,
		(0.035f + 0.17f * hitStrength) * damagePulse);
	const sf::Vector2f outer[] = {{0,0},{size.x,0},size,{0,size.y}};
	const sf::Vector2f inner[] = {{inset,inset},{size.x-inset,inset},{size.x-inset,size.y-inset},{inset,size.y-inset}};
	sf::Vertex border[10];
	for (int i = 0; i <= 4; ++i)
	{
		border[2*i] = sf::Vertex(outer[i%4], sf::Color(165, 18, 25, alpha));
		border[2*i+1] = sf::Vertex(inner[i%4], sf::Color(165, 18, 25, 0));
	}
	target.draw(border, 10, sf::TriangleStrip);
}

void Status::drawExperience(sf::RenderTarget& target) const
{
	if (!active)
		return;
	const float width = target.getView().getSize().x;
	constexpr float height = 8.f;
	const int level = static_cast<int>(displayedExperience) + 1;
	const double fraction = Actor::experienceTarget(level) == 0
		? 1. : displayedExperience - (level - 1);
	sf::RectangleShape bar({width, height});
	bar.setFillColor(sf::Color(68, 51, 36));
	target.draw(bar);

	const float fillWidth = static_cast<float>(width * fraction);
	const float movingWidth = brickPause > 0. ? std::min(fillWidth, static_cast<float>(width * addedBrick)) : 0.f;
	const float settledWidth = fillWidth - movingWidth;
	bar.setSize({settledWidth, height});
	bar.setFillColor(sf::Color(229, 182, 91));
	target.draw(bar);
	if (movingWidth > 0.f)
	{
		const double phase = 1. - brickPause / brickPauseDuration;
		const float growth = static_cast<float>(std::sin(3.141593 * phase));
		const float extraWidth = std::min(7.f, movingWidth * 0.30f) * growth;
		bar.setPosition(settledWidth - extraWidth / 2.f, -2.f * growth);
		bar.setSize({movingWidth + extraWidth, height + 4.f * growth});
		target.draw(bar);
	}
}

void Status::drawUpgradeHint(sf::RenderTarget& target, int points, const std::wstring& key) const
{
	sf::Text hint(translate(L"Upgrade points: ", L"Очки прокачки: ") + std::to_wstring(points)
		+ translate(L"   [", L"   [") + key + translate(L"] Upgrade tree", L"] Дерево прокачки"),
		*texts[Level].getFont(), 18);
	hint.setFillColor(sf::Color(245, 204, 139));
	hint.setOutlineColor(sf::Color::Black);
	hint.setOutlineThickness(1.f);
	const auto bounds = hint.getLocalBounds();
	hint.setPosition((target.getView().getSize().x - bounds.width) / 2.f - bounds.left, 13.f);
	target.draw(hint);
}

void Status::drawBiome(sf::RenderTarget& target, int depth) const
{
	const auto scene = target.getView().getSize();
	const float centerX = scene.x / 2.f;
	const float centerY = scene.y * 0.34f;

	const auto& font = *texts[Level].getFont();
	static constexpr const wchar_t* names[][2] = {
		{L"SLATE VAULTS", L"СЛАНЦЕВЫЕ СВОДЫ"},
		{L"COPPER DRAINS", L"МЕДНЫЕ СТОКИ"},
		{L"ASHEN ADITS", L"ПЕПЕЛЬНЫЕ ШТОЛЬНИ"},
		{L"TWILIGHT CHASM", L"СУМЕРЕЧНЫЙ ПРОВАЛ"},
		{L"BONE ABYSS", L"КОСТЯНАЯ БЕЗДНА"},
	};
	const auto& name = names[Level::biomeIndex(depth)];
	sf::Text headline(translate(name[0], name[1]), font, 48);
	sf::Text floor(translate(L"Floor ", L"\u042d\u0442\u0430\u0436 ") + std::to_wstring(depth), font, 20);
	headline.setStyle(sf::Text::Bold);
	headline.setOutlineColor(sf::Color::Black);
	headline.setOutlineThickness(3.f);
	headline.setFillColor(sf::Color(245, 204, 139));
	floor.setOutlineColor(sf::Color::Black);
	floor.setOutlineThickness(2.f);
	const auto drawCentered = [&](sf::Text& line, float y)
	{
		const auto bounds = line.getLocalBounds();
		line.setOrigin(bounds.left + bounds.width / 2.f, bounds.top + bounds.height / 2.f);
		line.setPosition(centerX, y);
		target.draw(line);
	};
	drawCentered(headline, centerY - 11.f);
	drawCentered(floor, centerY + 33.f);
}

