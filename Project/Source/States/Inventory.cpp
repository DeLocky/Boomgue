#include "Inventory.hpp"
#include "../Utility/Language.hpp"
#include "StateStack.hpp"
#include "../Game/Console.hpp"
#include "../Game/Controls.hpp"
#include "../World/World.hpp"
#include "../Action/ItemAction.hpp"
#include "../Graphics/Color.hpp"

#include "../World/Items/Armor.hpp"
#include "../World/Items/Ring.hpp"
#include "../World/Items/Stick.hpp"
#include "../World/Items/Weapon.hpp"

#include "../World/Items/Potion.hpp"
#include "../World/Items/Scroll.hpp"
#include <sstream>
#include <algorithm>
#include <cwctype> // iswalpha, towupper

const wchar_t* Inventory::itemMechanic(ItemType type, int which)
{
	switch (type)
	{
	case ItemType::Potion:
		switch (which)
		{
		case Potion::Confuse:
			return translate(L"Movement can take you in a random direction.", L"\u0425\u043e\u0434\u044c\u0431\u0430 \u043c\u043e\u0436\u0435\u0442 \u0443\u0432\u0435\u0441\u0442\u0438 \u0433\u0435\u0440\u043e\u044f \u0432 \u0441\u043b\u0443\u0447\u0430\u0439\u043d\u0443\u044e \u0441\u0442\u043e\u0440\u043e\u043d\u0443.");
		case Potion::Hallucinate:
			return translate(L"Colours and glyphs change, obscuring monsters' identities.", L"\u0426\u0432\u0435\u0442\u0430 \u0438 \u0441\u0438\u043c\u0432\u043e\u043b\u044b \u043c\u0435\u043d\u044f\u044e\u0442\u0441\u044f. \u041c\u043e\u043d\u0441\u0442\u0440\u043e\u0432 \u0442\u0440\u0443\u0434\u043d\u0435\u0435 \u0443\u0437\u043d\u0430\u0442\u044c.");
		case Potion::Poison:
			return translate(L"Lose 1–3 strength unless protected by a sustain strength ring.", L"\u0422\u0435\u0440\u044f\u0435\u0448\u044c 1\u20133 \u0441\u0438\u043b\u044b. \u041a\u043e\u043b\u044c\u0446\u043e \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f \u0441\u0438\u043b\u044b \u0437\u0430\u0449\u0438\u0449\u0430\u0435\u0442 \u043e\u0442 \u044f\u0434\u0430.");
		case Potion::Strength:
			return translate(L"Gain strength, which affects accuracy and damage.", L"\u041f\u043e\u0432\u044b\u0448\u0430\u0435\u0442 \u0441\u0438\u043b\u0443 \u0433\u0435\u0440\u043e\u044f. \u0421\u0438\u043b\u0430 \u0432\u043b\u0438\u044f\u0435\u0442 \u043d\u0430 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0435 \u0438 \u0443\u0440\u043e\u043d.");
		case Potion::SeeInvisible:
			return translate(L"See enemies hidden by invisibility.", L"\u041f\u043e\u0437\u0432\u043e\u043b\u044f\u0435\u0442 \u0443\u0432\u0438\u0434\u0435\u0442\u044c \u0441\u043a\u0440\u044b\u0442\u044b\u0445 \u043d\u0435\u0432\u0438\u0434\u0438\u043c\u043e\u0441\u0442\u044c\u044e \u0432\u0440\u0430\u0433\u043e\u0432.");
		case Potion::Healing:
			return translate(L"Restore HP. Excess healing can raise maximum HP.", L"\u0412\u043e\u0437\u0432\u0440\u0430\u0449\u0430\u0435\u0442 \u043f\u043e\u0442\u0435\u0440\u044f\u043d\u043d\u044b\u0435 \u041e\u0417. \u0418\u0437\u0431\u044b\u0442\u043e\u043a \u043b\u0435\u0447\u0435\u043d\u0438\u044f \u043c\u043e\u0436\u0435\u0442 \u0443\u0432\u0435\u043b\u0438\u0447\u0438\u0442\u044c \u0437\u0430\u043f\u0430\u0441 \u041e\u0417.");
		case Potion::MonsterFind:
			return translate(L"Spot monsters beyond normal sight.", L"\u041f\u043e\u043a\u0430\u0437\u044b\u0432\u0430\u0435\u0442 \u0432\u0440\u0430\u0433\u043e\u0432 \u0437\u0430 \u043f\u0440\u0435\u0434\u0435\u043b\u0430\u043c\u0438 \u043e\u0431\u044b\u0447\u043d\u043e\u0433\u043e \u043e\u0431\u0437\u043e\u0440\u0430.");
		case Potion::MagicFind:
			return translate(L"Reveal magical items on this floor.", L"\u041e\u0442\u043c\u0435\u0447\u0430\u0435\u0442 \u043c\u0430\u0433\u0438\u0447\u0435\u0441\u043a\u0438\u0435 \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u044b \u043d\u0430 \u044d\u0442\u0430\u0436\u0435.");
		case Potion::RaiseLevel:
			return translate(L"Gain a level and increase maximum HP.", L"\u041f\u043e\u0434\u043d\u0438\u043c\u0430\u0435\u0442 \u0443\u0440\u043e\u0432\u0435\u043d\u044c \u0433\u0435\u0440\u043e\u044f \u0438 \u0443\u0432\u0435\u043b\u0438\u0447\u0438\u0432\u0430\u0435\u0442 \u0437\u0430\u043f\u0430\u0441 \u041e\u0417.");
		case Potion::ExtraHeal:
			return translate(L"A stronger heal that can increase maximum HP.", L"\u0423\u0441\u0438\u043b\u0435\u043d\u043d\u043e\u0435 \u043b\u0435\u0447\u0435\u043d\u0438\u0435 \u0432\u043e\u0437\u0432\u0440\u0430\u0449\u0430\u0435\u0442 \u0431\u043e\u043b\u044c\u0448\u0435 \u041e\u0417 \u0438 \u043c\u043e\u0436\u0435\u0442 \u043f\u043e\u0432\u044b\u0441\u0438\u0442\u044c \u0438\u0445 \u043c\u0430\u043a\u0441\u0438\u043c\u0443\u043c.");
		case Potion::Haste:
			return translate(L"Gain extra actions. Another dose while hasted causes fainting.", L"\u0414\u0430\u0451\u0442 \u0434\u043e\u043f\u043e\u043b\u043d\u0438\u0442\u0435\u043b\u044c\u043d\u044b\u0435 \u0434\u0435\u0439\u0441\u0442\u0432\u0438\u044f. \u041f\u043e\u0432\u0442\u043e\u0440\u043d\u0430\u044f \u0434\u043e\u0437\u0430 \u0432\u043e \u0432\u0440\u0435\u043c\u044f \u0443\u0441\u043a\u043e\u0440\u0435\u043d\u0438\u044f \u0432\u044b\u0437\u044b\u0432\u0430\u0435\u0442 \u043e\u0431\u043c\u043e\u0440\u043e\u043a.");
		case Potion::Restore:
			return translate(L"Restore lost strength to its previous maximum.", L"\u0412\u043e\u0437\u0432\u0440\u0430\u0449\u0430\u0435\u0442 \u0443\u0442\u0440\u0430\u0447\u0435\u043d\u043d\u0443\u044e \u0441\u0438\u043b\u0443 \u0434\u043e \u043f\u0440\u0435\u0436\u043d\u0435\u0433\u043e \u043c\u0430\u043a\u0441\u0438\u043c\u0443\u043c\u0430.");
		case Potion::Blind:
			return translate(L"Sight shrinks to your own tile.", L"\u041e\u0431\u0437\u043e\u0440 \u0441\u0443\u0436\u0430\u0435\u0442\u0441\u044f \u0434\u043e \u043a\u043b\u0435\u0442\u043a\u0438 \u0433\u0435\u0440\u043e\u044f.");
		case Potion::SecretSight:
			return translate(L"Marks hidden entrances with ? for 8 seconds. Blast the marked wall to open it.", L"На 8 секунд отмечает тайные входы знаком ?. Взорви бомбу у отмеченной стены.");
		case Potion::Levitate:
			return translate(L"Float over floor traps.", L"\u041f\u0430\u0440\u0438\u0448\u044c \u043d\u0430\u0434 \u043f\u043e\u043b\u043e\u043c \u0438 \u043f\u0440\u043e\u0445\u043e\u0434\u0438\u0448\u044c \u043d\u0430\u0434 \u043b\u043e\u0432\u0443\u0448\u043a\u0430\u043c\u0438.");
		}
		break;
	case ItemType::Stick:
		switch (which)
		{
		case Stick::Light:
			return translate(L"Lights a room or traces a corridor to its next bend or junction.", L"\u0412 \u043a\u043e\u043c\u043d\u0430\u0442\u0435 \u043e\u0442\u043a\u0440\u044b\u0432\u0430\u0435\u0442 \u043f\u043e\u043b \u0438 \u0441\u0442\u0435\u043d\u044b. \u0412 \u043a\u043e\u0440\u0438\u0434\u043e\u0440\u0435 \u0441\u0432\u0435\u0442 \u0438\u0434\u0451\u0442 \u043f\u043e \u043d\u0430\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u044e \u0434\u043e \u043f\u043e\u0432\u043e\u0440\u043e\u0442\u0430 \u0438\u043b\u0438 \u0440\u0430\u0437\u0432\u0438\u043b\u043a\u0438.");
		case Stick::Invisibility:
			return translate(L"Hides the target monster. It can still attack. See invisible lets you track it.", L"\u0421\u043a\u0440\u044b\u0432\u0430\u0435\u0442 \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u043e\u0433\u043e \u043c\u043e\u043d\u0441\u0442\u0440\u0430 \u0438\u0437 \u0432\u0438\u0434\u0443. \u041e\u043d \u0432\u0441\u0451 \u0435\u0449\u0451 \u043c\u043e\u0436\u0435\u0442 \u0430\u0442\u0430\u043a\u043e\u0432\u0430\u0442\u044c. \u0423\u0432\u0438\u0434\u0435\u0442\u044c \u0435\u0433\u043e \u043f\u043e\u043c\u043e\u0433\u0430\u0435\u0442 \u0437\u0440\u0435\u043d\u0438\u0435 \u043d\u0435\u0432\u0438\u0434\u0438\u043c\u043e\u0433\u043e.");
		case Stick::Lightning:
		case Stick::Fire:
		case Stick::Cold:
			return translate(L"A bolt deals 6–36 damage if it hits. The target can evade it.", L"\u041b\u0443\u0447 \u043d\u0430\u043d\u043e\u0441\u0438\u0442 6\u201336 \u0443\u0440\u043e\u043d\u0430 \u043f\u0440\u0438 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0438. \u0426\u0435\u043b\u044c \u043c\u043e\u0436\u0435\u0442 \u0438\u0437\u0431\u0435\u0436\u0430\u0442\u044c \u0443\u0434\u0430\u0440\u0430.");
		case Stick::Polymorph:
			return translate(L"Transform the target into a monster with different abilities.", L"\u041f\u0440\u0435\u0432\u0440\u0430\u0449\u0430\u0435\u0442 \u0446\u0435\u043b\u044c \u0432 \u043c\u043e\u043d\u0441\u0442\u0440\u0430 \u0434\u0440\u0443\u0433\u043e\u0433\u043e \u0432\u0438\u0434\u0430 \u0441 \u0435\u0433\u043e \u0441\u043f\u043e\u0441\u043e\u0431\u043d\u043e\u0441\u0442\u044f\u043c\u0438.");
		case Stick::Missile:
			return translate(L"Fire a damaging magic missile in the chosen direction.", L"\u0412\u044b\u043f\u0443\u0441\u043a\u0430\u0435\u0442 \u043c\u0430\u0433\u0438\u0447\u0435\u0441\u043a\u0438\u0439 \u0441\u043d\u0430\u0440\u044f\u0434 \u043f\u043e \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u043e\u043c\u0443 \u043d\u0430\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u044e.");
		case Stick::Haste:
			return translate(L"Haste the target monster so it acts more often.", L"\u0423\u0441\u043a\u043e\u0440\u044f\u0435\u0442 \u043c\u043e\u043d\u0441\u0442\u0440\u0430: \u043e\u043d \u0434\u0435\u0439\u0441\u0442\u0432\u0443\u0435\u0442 \u0447\u0430\u0449\u0435.");
		case Stick::Slow:
			return translate(L"Slow the target monster to gain time to retreat.", L"\u0417\u0430\u043c\u0435\u0434\u043b\u044f\u0435\u0442 \u043c\u043e\u043d\u0441\u0442\u0440\u0430, \u0434\u0430\u0432\u0430\u044f \u0432\u0440\u0435\u043c\u044f \u043e\u0442\u043e\u0439\u0442\u0438.");
		case Stick::Drain:
			return translate(L"Spend half your current HP to deal damage shared among targets.", L"\u041f\u043e\u043b\u043e\u0432\u0438\u043d\u0430 \u0442\u0435\u043a\u0443\u0449\u0438\u0445 \u041e\u0417 \u0433\u0435\u0440\u043e\u044f \u0440\u0430\u0441\u0445\u043e\u0434\u0443\u0435\u0442\u0441\u044f \u043d\u0430 \u0443\u0440\u043e\u043d \u043f\u043e \u0446\u0435\u043b\u044f\u043c.");
		case Stick::Nothing:
			return translate(L"Spends a charge without an effect.", L"\u0417\u0430\u0440\u044f\u0434 \u0442\u0440\u0430\u0442\u0438\u0442\u0441\u044f \u0432\u043f\u0443\u0441\u0442\u0443\u044e.");
		case Stick::TeleportAway:
			return translate(L"Move the monster elsewhere on this floor.", L"\u0423\u043d\u043e\u0441\u0438\u0442 \u043c\u043e\u043d\u0441\u0442\u0440\u0430 \u0432 \u0434\u0440\u0443\u0433\u043e\u0435 \u043c\u0435\u0441\u0442\u043e \u043d\u0430 \u044d\u0442\u0430\u0436\u0435.");
		case Stick::TeleportTo:
			return translate(L"Bring the monster close to you.", L"\u041f\u0435\u0440\u0435\u043d\u043e\u0441\u0438\u0442 \u0446\u0435\u043b\u044c \u043a \u0433\u0435\u0440\u043e\u044e.");
		case Stick::Cancel:
			return translate(L"Suppress the target's special attack and clear invisibility and confusion.", L"\u041b\u0438\u0448\u0430\u0435\u0442 \u0446\u0435\u043b\u044c \u043e\u0441\u043e\u0431\u043e\u0439 \u0430\u0442\u0430\u043a\u0438 \u0438 \u0441\u043d\u0438\u043c\u0430\u0435\u0442 \u043d\u0435\u0432\u0438\u0434\u0438\u043c\u043e\u0441\u0442\u044c \u0438 \u0437\u0430\u043c\u0435\u0448\u0430\u0442\u0435\u043b\u044c\u0441\u0442\u0432\u043e.");
		}
		break;
	case ItemType::Scroll:
		switch (which)
		{
		case Scroll::Confuse:
			return translate(L"Your next hit confuses the enemy, making it wander.", L"\u0421\u043b\u0435\u0434\u0443\u044e\u0449\u0435\u0435 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0435 \u0441\u0431\u0438\u0432\u0430\u0435\u0442 \u0432\u0440\u0430\u0433\u0430 \u0441 \u0442\u043e\u043b\u043a\u0443: \u043e\u043d \u043c\u043e\u0436\u0435\u0442 \u043f\u043e\u0439\u0442\u0438 \u0432 \u0441\u043b\u0443\u0447\u0430\u0439\u043d\u0443\u044e \u0441\u0442\u043e\u0440\u043e\u043d\u0443.");
		case Scroll::Map:
			return translate(L"Reveal the layout of this floor.", L"\u041e\u0442\u043c\u0435\u0447\u0430\u0435\u0442 \u043f\u043b\u0430\u043d \u044d\u0442\u0430\u0436\u0430 \u043a\u0430\u043a \u0438\u0441\u0441\u043b\u0435\u0434\u043e\u0432\u0430\u043d\u043d\u044b\u0439.");
		case Scroll::Hold:
			return translate(L"Hold nearby monsters in place.", L"\u0423\u0434\u0435\u0440\u0436\u0438\u0432\u0430\u0435\u0442 \u0431\u043b\u0438\u0436\u0430\u0439\u0448\u0438\u0445 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432 \u043d\u0430 \u043c\u0435\u0441\u0442\u0435.");
		case Scroll::Sleep:
			return translate(L"Fall asleep and skip turns until you wake.", L"\u0413\u0435\u0440\u043e\u0439 \u0437\u0430\u0441\u044b\u043f\u0430\u0435\u0442 \u0438 \u0432\u044b\u043d\u0443\u0436\u0434\u0435\u043d \u043f\u0440\u043e\u043f\u0443\u0441\u043a\u0430\u0442\u044c \u0445\u043e\u0434\u044b.");
		case Scroll::EnchantArmor:
			return translate(L"Improve your worn armour and remove its curse.", L"\u0423\u0441\u0438\u043b\u0438\u0432\u0430\u0435\u0442 \u043d\u0430\u0434\u0435\u0442\u0443\u044e \u0431\u0440\u043e\u043d\u044e \u0438 \u0441\u043d\u0438\u043c\u0430\u0435\u0442 \u0441 \u043d\u0435\u0451 \u043f\u0440\u043e\u043a\u043b\u044f\u0442\u0438\u0435.");
		case Scroll::IdPotion:
		case Scroll::IdScroll:
		case Scroll::IdWeapon:
		case Scroll::IdArmor:
		case Scroll::IdRingOrStick:
			return translate(L"Identify a matching item to reveal its properties.", L"\u041e\u043f\u043e\u0437\u043d\u0430\u0451\u0442 \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u044b\u0439 \u043f\u0440\u0435\u0434\u043c\u0435\u0442 \u043f\u043e\u0434\u0445\u043e\u0434\u044f\u0449\u0435\u0433\u043e \u0442\u0438\u043f\u0430 \u0438 \u043e\u0442\u043a\u0440\u044b\u0432\u0430\u0435\u0442 \u0435\u0433\u043e \u0441\u0432\u043e\u0439\u0441\u0442\u0432\u0430.");
		case Scroll::Scare:
			return translate(L"On the floor it keeps monsters off its tile.", L"\u041d\u0430 \u043f\u043e\u043b\u0443 \u043e\u0442\u043f\u0443\u0433\u0438\u0432\u0430\u0435\u0442 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432 \u043e\u0442 \u044d\u0442\u043e\u0439 \u043a\u043b\u0435\u0442\u043a\u0438.");
		case Scroll::FoodFind:
			return translate(L"Locate food on this floor.", L"\u041f\u043e\u043a\u0430\u0437\u044b\u0432\u0430\u0435\u0442 \u043c\u0435\u0441\u0442\u043e\u043f\u043e\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u0435\u0434\u044b \u043d\u0430 \u044d\u0442\u0430\u0436\u0435.");
		case Scroll::Teleport:
			return translate(L"Move to another spot on this floor.", L"\u041f\u0435\u0440\u0435\u043d\u043e\u0441\u0438\u0442 \u0433\u0435\u0440\u043e\u044f \u0432 \u0434\u0440\u0443\u0433\u043e\u0435 \u043c\u0435\u0441\u0442\u043e \u043d\u0430 \u044d\u0442\u0430\u0436\u0435.");
		case Scroll::EnchantWeapon:
			return translate(L"Improve the wielded weapon and lift its curse.", L"\u0423\u043b\u0443\u0447\u0448\u0430\u0435\u0442 \u043e\u0440\u0443\u0436\u0438\u0435 \u0432 \u0440\u0443\u043a\u0435 \u0438 \u0441\u043d\u0438\u043c\u0430\u0435\u0442 \u0435\u0433\u043e \u043f\u0440\u043e\u043a\u043b\u044f\u0442\u0438\u0435.");
		case Scroll::Create:
			return translate(L"Can summon a monster beside you.", L"\u041c\u043e\u0436\u0435\u0442 \u0441\u043e\u0437\u0434\u0430\u0442\u044c \u043c\u043e\u043d\u0441\u0442\u0440\u0430 \u0440\u044f\u0434\u043e\u043c \u0441 \u0433\u0435\u0440\u043e\u0435\u043c.");
		case Scroll::Remove:
			return translate(L"Lift curses on equipped gear so it can be removed.", L"\u0421\u043d\u0438\u043c\u0430\u0435\u0442 \u043f\u0440\u043e\u043a\u043b\u044f\u0442\u0438\u0435 \u0441 \u044d\u043a\u0438\u043f\u0438\u0440\u043e\u0432\u043a\u0438, \u043f\u043e\u0437\u0432\u043e\u043b\u044f\u044f \u0435\u0451 \u0441\u043d\u044f\u0442\u044c.");
		case Scroll::Aggravate:
			return translate(L"Alert monsters on this floor to your presence.", L"\u041f\u0440\u0438\u0432\u043b\u0435\u043a\u0430\u0435\u0442 \u0432\u043d\u0438\u043c\u0430\u043d\u0438\u0435 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432 \u044d\u0442\u0430\u0436\u0430 \u043a \u0433\u0435\u0440\u043e\u044e.");
		case Scroll::Protect:
			return translate(L"Protect worn armour from rust.", L"\u0417\u0430\u0449\u0438\u0449\u0430\u0435\u0442 \u043d\u0430\u0434\u0435\u0442\u0443\u044e \u0431\u0440\u043e\u043d\u044e \u043e\u0442 \u0440\u0436\u0430\u0432\u0447\u0438\u043d\u044b.");
		}
		break;
	case ItemType::Ring:
		switch (which)
		{
		case Ring::Protect:
			return translate(L"Adjusts your defence while worn.", L"\u041c\u0435\u043d\u044f\u0435\u0442 \u0437\u0430\u0449\u0438\u0442\u0443 \u0433\u0435\u0440\u043e\u044f, \u043f\u043e\u043a\u0430 \u043a\u043e\u043b\u044c\u0446\u043e \u043d\u0430\u0434\u0435\u0442\u043e.");
		case Ring::AddStrength:
			return translate(L"Changes strength, affecting your attacks.", L"\u041c\u0435\u043d\u044f\u0435\u0442 \u0441\u0438\u043b\u0443 \u0438 \u0442\u0435\u043c \u0441\u0430\u043c\u044b\u043c \u0432\u043b\u0438\u044f\u0435\u0442 \u043d\u0430 \u0430\u0442\u0430\u043a\u0438.");
		case Ring::SustainStrength:
			return translate(L"Prevent poison from reducing strength.", L"\u0417\u0430\u0449\u0438\u0449\u0430\u0435\u0442 \u0441\u0438\u043b\u0443 \u0433\u0435\u0440\u043e\u044f \u043e\u0442 \u044f\u0434\u0430.");
		case Ring::Search:
			return translate(L"Automatic searching is currently inactive.", L"\u0410\u0432\u0442\u043e\u043c\u0430\u0442\u0438\u0447\u0435\u0441\u043a\u0438\u0439 \u043f\u043e\u0438\u0441\u043a \u043b\u043e\u0432\u0443\u0448\u0435\u043a \u043f\u043e\u043a\u0430 \u043d\u0435 \u0434\u0435\u0439\u0441\u0442\u0432\u0443\u0435\u0442.");
		case Ring::SeeInvisible:
			return translate(L"See invisible monsters while wearing the ring.", L"\u041f\u043e\u0437\u0432\u043e\u043b\u044f\u0435\u0442 \u0432\u0438\u0434\u0435\u0442\u044c \u043d\u0435\u0432\u0438\u0434\u0438\u043c\u044b\u0445 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432, \u043f\u043e\u043a\u0430 \u043a\u043e\u043b\u044c\u0446\u043e \u043d\u0430\u0434\u0435\u0442\u043e.");
		case Ring::Nothing:
			return translate(L"This ring has no active power.", L"\u0423 \u043a\u043e\u043b\u044c\u0446\u0430 \u043d\u0435\u0442 \u0430\u043a\u0442\u0438\u0432\u043d\u043e\u0433\u043e \u0441\u0432\u043e\u0439\u0441\u0442\u0432\u0430.");
		case Ring::Aggravate:
			return translate(L"Draws newly appearing monsters toward you.", L"\u041f\u0440\u0438\u0432\u043b\u0435\u043a\u0430\u0435\u0442 \u0432\u043d\u0438\u043c\u0430\u043d\u0438\u0435 \u043f\u043e\u044f\u0432\u043b\u044f\u044e\u0449\u0438\u0445\u0441\u044f \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432.");
		case Ring::AddHit:
			return translate(L"Changes the chance of hitting with a weapon.", L"\u041c\u0435\u043d\u044f\u0435\u0442 \u0432\u0435\u0440\u043e\u044f\u0442\u043d\u043e\u0441\u0442\u044c \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u044f \u043e\u0440\u0443\u0436\u0438\u0435\u043c.");
		case Ring::AddDamage:
			return translate(L"Changes weapon damage on a successful hit.", L"\u041c\u0435\u043d\u044f\u0435\u0442 \u0443\u0440\u043e\u043d \u043e\u0440\u0443\u0436\u0438\u044f \u043f\u0440\u0438 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0438.");
		case Ring::Regenerate:
			return translate(L"Regain extra HP as turns pass.", L"\u0412\u043e\u0441\u0441\u0442\u0430\u043d\u0430\u0432\u043b\u0438\u0432\u0430\u0435\u0442 \u0434\u043e\u043f\u043e\u043b\u043d\u0438\u0442\u0435\u043b\u044c\u043d\u044b\u0435 \u041e\u0417 \u0441 \u0445\u043e\u0434\u0430\u043c\u0438.");
		case Ring::Digest:
			return translate(L"Affects food use while worn.", L"\u041c\u0435\u043d\u044f\u0435\u0442 \u0441\u043a\u043e\u0440\u043e\u0441\u0442\u044c \u0440\u0430\u0441\u0445\u043e\u0434\u0430 \u0435\u0434\u044b \u043f\u0440\u0438 \u043d\u043e\u0448\u0435\u043d\u0438\u0438.");
		case Ring::Teleport:
			return translate(L"May randomly teleport you during a turn.", L"\u041c\u043e\u0436\u0435\u0442 \u0441\u043b\u0443\u0447\u0430\u0439\u043d\u043e \u043f\u0435\u0440\u0435\u043d\u0435\u0441\u0442\u0438 \u0433\u0435\u0440\u043e\u044f \u0432 \u0434\u0440\u0443\u0433\u043e\u0435 \u043c\u0435\u0441\u0442\u043e.");
		case Ring::Stealth:
			return translate(L"Helps you slip past sleeping monsters.", L"\u041f\u043e\u043c\u043e\u0433\u0430\u0435\u0442 \u043f\u0440\u043e\u0439\u0442\u0438 \u043c\u0438\u043c\u043e \u0441\u043f\u044f\u0449\u0438\u0445 \u043c\u043e\u043d\u0441\u0442\u0440\u043e\u0432.");
		case Ring::MaintainArmor:
			return translate(L"Keeps rust from damaging your armour.", L"\u0421\u043e\u0445\u0440\u0430\u043d\u044f\u0435\u0442 \u0437\u0430\u0449\u0438\u0442\u0443 \u0431\u0440\u043e\u043d\u0438 \u043f\u0440\u0438 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0438 \u0440\u0436\u0430\u0432\u0447\u0438\u043d\u044b.");
		}
		break;
	case ItemType::Bomb: return translate(L"Blast reaches adjacent tiles and open diagonals. Opens secret entrances.", L"\u0412\u0437\u0440\u044b\u0432 \u043f\u043e\u0440\u0430\u0436\u0430\u0435\u0442 \u0441\u043e\u0441\u0435\u0434\u043d\u0438\u0435 \u043a\u043b\u0435\u0442\u043a\u0438 \u0438 \u043e\u0442\u043a\u0440\u044b\u0442\u044b\u0435 \u0434\u0438\u0430\u0433\u043e\u043d\u0430\u043b\u0438. \u0412\u0441\u043a\u0440\u044b\u0432\u0430\u0435\u0442 \u0432\u0445\u043e\u0434\u044b \u0432 \u0441\u0435\u043a\u0440\u0435\u0442\u043a\u0438.");
	case ItemType::SmallBomb: return translate(L"Hits the centre and adjacent tiles in a cross. Opens secret entrances.", L"\u0412\u0437\u0440\u044b\u0432 \u0431\u044c\u0451\u0442 \u043a\u0440\u0435\u0441\u0442\u043e\u043c. \u0412\u0441\u043a\u0440\u044b\u0432\u0430\u0435\u0442 \u0432\u0445\u043e\u0434\u044b \u0432 \u0441\u0435\u043a\u0440\u0435\u0442\u043a\u0438.");
	case ItemType::Gold: return translate(L"Adds gold to the hero's purse.", L"Пополняет запас золота героя.");
	case ItemType::Amulet: return translate(L"The objective of the dungeon. Bring it to the surface to win.", L"Цель забега. Вынеси амулет на поверхность для победы.");
	case ItemType::Food: return translate(L"Replenishes food reserves to delay hunger and fainting.", L"\u041f\u043e\u043f\u043e\u043b\u043d\u044f\u0435\u0442 \u0437\u0430\u043f\u0430\u0441 \u0441\u044b\u0442\u043e\u0441\u0442\u0438 \u0438 \u043e\u0442\u0434\u0430\u043b\u044f\u0435\u0442 \u0433\u043e\u043b\u043e\u0434 \u0438 \u043e\u0431\u043c\u043e\u0440\u043e\u043a.");
	case ItemType::Armor: return translate(L"Higher protection makes enemy attacks less likely to hit.", L"\u0427\u0435\u043c \u0432\u044b\u0448\u0435 \u0437\u0430\u0449\u0438\u0442\u0430, \u0442\u0435\u043c \u0442\u0440\u0443\u0434\u043d\u0435\u0435 \u0432\u0440\u0430\u0433\u0443 \u043f\u043e\u043f\u0430\u0441\u0442\u044c \u043f\u043e \u0433\u0435\u0440\u043e\u044e.");
	case ItemType::Weapon: return translate(L"Accuracy affects the hit roll. Damage bonus applies on a hit.", L"\u0422\u043e\u0447\u043d\u043e\u0441\u0442\u044c \u0432\u043b\u0438\u044f\u0435\u0442 \u043d\u0430 \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u0435. \u0411\u043e\u043d\u0443\u0441 \u0443\u0440\u043e\u043d\u0430 \u043f\u0440\u0438\u0431\u0430\u0432\u043b\u044f\u0435\u0442\u0441\u044f \u043f\u0440\u0438 \u0443\u0434\u0430\u0447\u043d\u043e\u043c \u0443\u0434\u0430\u0440\u0435.");
	default: break;
	}
	return L"";
}

namespace
{
	const std::wstring hotkeys = L"abcdefghijklmnopqrstuvwxyz";
}

Inventory::Inventory(Actor& actor, Mode mode)
	: actor(actor)
	, mode(mode)
{
	refreshItems();
}

void Inventory::refreshItems()
{
	items.clear();
	switch (mode)
	{
	case Normal:
	case Apply:
	case Drop:
		for (const auto& item : actor.pack)
			items.emplace_back(item.get());
		break;

	case Throw:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Weapon || item->isBomb())
				items.emplace_back(item.get());
		break;

	case IdPotion:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Potion && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdScroll:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Scroll && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdWeapon:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Weapon && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdArmor:
		for (const auto& item : actor.pack)
			if (item->getType() == ItemType::Armor && !item->isIdentified())
				items.emplace_back(item.get());
		break;

	case IdRingOrStick:
		for (const auto& item : actor.pack)
			if ((item->getType() == ItemType::Ring || item->getType() == ItemType::Stick) && !item->isIdentified())
				items.emplace_back(item.get());
		break;
	}
	selected = items.empty() ? -1 : std::clamp(selected, 0, static_cast<int>(items.size()) - 1);
}

void Inventory::handleKeyboard(sf::Keyboard::Key key)
{
	const auto command = Controls::canonical(key);
	if (command == sf::Keyboard::E && mode == Normal)
	{
		stack->popState();
		return;
	}

	const auto isDirection = [](sf::Keyboard::Key input)
	{
		return input == sf::Keyboard::Up || input == sf::Keyboard::Down
			|| input == sf::Keyboard::Left || input == sf::Keyboard::Right
			|| input == sf::Keyboard::Numpad2 || input == sf::Keyboard::Numpad4
			|| input == sf::Keyboard::Numpad6 || input == sf::Keyboard::Numpad8;
	};
	if (isDirection(command) || command == sf::Keyboard::Space)
		key = command;
	if (getWorld().isTurnAnimating() && !isDirection(key))
		return;

	if (currentCommand >= 0)
	{
		switch (key)
		{
		case sf::Keyboard::Escape:
		case sf::Keyboard::Insert:
		case sf::Keyboard::Numpad0:
			currentCommand = -1; // Close popup
			break;

		case sf::Keyboard::Up:
		case sf::Keyboard::Left:
		case sf::Keyboard::Numpad8:
		case sf::Keyboard::Numpad4:
			currentCommand = (currentCommand + commands.size() - 1) % commands.size();
			playSound(SoundID::Bell);
			break;

		case sf::Keyboard::Down:
		case sf::Keyboard::Right:
		case sf::Keyboard::Numpad2:
		case sf::Keyboard::Numpad6:
			currentCommand = (currentCommand + 1) % commands.size();
			playSound(SoundID::Bell);
			break;

		case sf::Keyboard::Space:
		case sf::Keyboard::Return:
			if (currentCommand == 0 && useEquipment())
				return;
			stack->popState();

			if (currentCommand == 1) // Drop
				drop();
			else if (currentCommand == 2) // Throw
				hurl();
			else // currentCommand == 0 // Apply
				use();

			playSound(SoundID::Bell);
			break;
		}

		return;
	}

	switch (key)
	{
	case sf::Keyboard::Escape:
	case sf::Keyboard::Insert:
	case sf::Keyboard::Numpad0:
		if (mode >= IdPotion && !items.empty())
			message(L"you must identify something.", Color::White);
		else
		{
			if (mode >= IdPotion)
			{
				getWorld().setPendingIdentification(-1);
				getWorld().endPlayerTurn();
			}
			stack->popState();
		}
		break;

	case sf::Keyboard::Up:
	case sf::Keyboard::Left:
	case sf::Keyboard::Numpad8:
	case sf::Keyboard::Numpad4:
		if (selected >= 0)
		{
			selected = (selected + items.size() - 1) % items.size();

			if (items.size() > 1)
				playSound(SoundID::Bell);
		}
		break;

	case sf::Keyboard::Down:
	case sf::Keyboard::Right:
	case sf::Keyboard::Numpad2:
	case sf::Keyboard::Numpad6:
		if (selected >= 0)
		{
			selected = (selected + 1) % items.size();

			if (items.size() > 1)
				playSound(SoundID::Bell);
		}
		break;

	case sf::Keyboard::Space:
	case sf::Keyboard::Return:
		if (selected >= 0 && !actor.isDead())
		{
			if (mode == Normal)
			{
				commands.clear();
				currentCommand = 0;

				Item& item = *items[selected];
				std::wstring command;

				switch (item.getType())
				{
				case ItemType::Potion:
					command = translate(L"Drink", L"\u0412\u044b\u043f\u0438\u0442\u044c");
					break;

				case ItemType::Scroll:
					command = translate(L"Read", L"\u0427\u0438\u0442\u0430\u0442\u044c");
					break;

				case ItemType::Food:
					command = translate(L"Eat", L"\u0421\u044a\u0435\u0441\u0442\u044c");
					break;

				case ItemType::Weapon:
				case ItemType::Armor:
				case ItemType::Ring:
					command = translate(L"Equip", L"\u041d\u0430\u0434\u0435\u0442\u044c");

					for (int j = 0; j < Actor::MaxSlot; ++j)
					{
						if (actor.getEquipment(static_cast<Actor::Slot>(j)) == &item)
						{
							command = translate(L"Remove", L"\u0421\u043d\u044f\u0442\u044c");
							break;
						}
					}
					break;

				case ItemType::Bomb:
				case ItemType::SmallBomb:
					command = translate(L"Throw", L"\u041c\u0435\u0442\u043d\u0443\u0442\u044c");
					break;

				case ItemType::Stick:
					command = translate(L"Zap", L"\u041d\u0430\u043f\u0440\u0430\u0432\u0438\u0442\u044c");
					break;

				default:
					command = translate(L"Use", L"\u041f\u0440\u0438\u043c\u0435\u043d\u0438\u0442\u044c");
					break;
				}

				commands.emplace_back(command);
				commands.emplace_back(translate(L"Drop", L"\u0411\u0440\u043e\u0441\u0438\u0442\u044c"));
				if (!item.isBomb())
					commands.emplace_back(translate(L"Throw", L"\u041c\u0435\u0442\u043d\u0443\u0442\u044c"));

				playSound(SoundID::StatsOpen);
			}

			else
			{
				if (useEquipment())
					return;
				stack->popState();

				if (mode == Drop)
					drop();
				else if (mode == Throw)
					hurl();
				else
					use();

				playSound(SoundID::Bell);
			}
		}
		break;
	}

	if (!isClassic())
		return;

	if (selected >= 0 && !actor.isDead() && key >= sf::Keyboard::A && key <= sf::Keyboard::Z)
	{
		wchar_t ch = L'a' + (key - sf::Keyboard::A);

		for (std::size_t i = 0; i < hotkeys.size(); ++i)
		{
			if (hotkeys[i] == ch && i < items.size())
			{
				selected = i;
				if (useEquipment())
					return;
				stack->popState();

				if (mode == Drop)
					drop();
				else if (mode == Throw)
					hurl();
				else
					use();
				
				playSound(SoundID::Bell);
				break;
			}
		}
	}
}

void Inventory::update(sf::Time dt)
{
	auto& world = getWorld();
	if (!world.isTurnAnimating())
		return;
	world.update(dt);
	refreshItems();
	if (!world.isTurnAnimating() && (actor.isDead() || actor.hasFlag(Actor::NoCommand)
		|| actor.hasFlag(Actor::IsImmobilized)))
		stack->popState();
}

void Inventory::drawAfter()
{
	const int width = 40;
	const int left = currentCommand >= 0 ? 6 : 21;
	const int totalRows = static_cast<int>(items.size());
	const int maxRows = console->getSize().y - 2;
	const int visibleRows = std::min(totalRows, maxRows);
	const int height = std::max(3, visibleRows + 2);
	const int top = height == console->getSize().y ? 0 : 1;
	const int firstRow = std::clamp(selected - visibleRows / 2, 0, totalRows - visibleRows);

	drawRect(left, top, width, height);

	std::wstring header;

	if (mode == Apply)
		header += translate(L" Use what? ", L" \u0427\u0442\u043e \u043f\u0440\u0438\u043c\u0435\u043d\u0438\u0442\u044c? ");
	else if (mode == Drop)
		header += translate(L" Drop what? ", L" \u0427\u0442\u043e \u0431\u0440\u043e\u0441\u0438\u0442\u044c? ");
	else if (mode == Throw)
		header += translate(L" Throw what? ", L" \u0427\u0442\u043e \u043c\u0435\u0442\u043d\u0443\u0442\u044c? ");
	else
		header += translate(L" Inventory ", L" \u0418\u043d\u0432\u0435\u043d\u0442\u0430\u0440\u044c ");
	
	std::size_t goldSign = header.size();

	header += L"$ " + std::to_wstring(actor.purse) + L" ";

	std::wstring footer = L" (" + std::to_wstring(actor.getNumItems()) + L"/" + std::to_wstring(Actor::MaxPackSize) + L") ";

	console->setString(left + (width - header.size()) / 2, top, header);
	console->setString(left + (width - footer.size()) / 2, top + height - 1, footer, Color::DarkGray);
	console->setColor(left + (width - header.size()) / 2 + goldSign, top, Color::Yellow, Console::TextLayer);

	if (firstRow > 0)
		console->setChar(left + width - 2, top + 1, L'^', Color::DarkGray);
	if (firstRow + visibleRows < totalRows)
		console->setChar(left + width - 2, top + height - 2, L'v', Color::DarkGray);

	for (int i = firstRow; i < firstRow + visibleRows; ++i)
	{
		Item& item = *items[i];
		std::wstring name;

		// "a) "
		if (isClassic())
		{
			if (i < Actor::MaxPackSize)
				name += hotkeys[i];
			else
				name += L'?';

			name += L") ";
		}

		// "> "
		else
		{
			if (i == selected)
				name += L"> ";
			else
				name += L"  ";
		}

		std::size_t charSign = name.size();

		name += item.getChar();
		name += L' ';

		std::size_t nameBegin = name.size();

		name += item.getAName();

		if (std::iswalpha(name[nameBegin]))
			name[nameBegin] = std::towupper(name[nameBegin]);

		if (static_cast<int>(name.size()) > width - 4)
		{
			name.resize(width - 7);
			name += L"...";
		}

		// TODO: �����ϰ� �ִ� ���� �������� �ĺ����� ���� ��쿡�� ���� ������ ǥ��

		int x = left + 2;
		int y = top + 1 + i - firstRow;

		if (item.isIdentified())
		{
			if (item.hasFlag(Item::IsCursed))
				console->setString(x, y, name, Color::Red);
			else
				console->setString(x, y, name);
		}

		else
			console->setString(x, y, name, Color::White);

		console->setColor(x, y, 2, 1, sf::Color::White, Console::TextLayer);
		console->setColor(x + charSign, y, item.getColor(), Console::TextLayer);

		for (int j = 0; j < Actor::MaxSlot; ++j)
		{
			if (actor.getEquipment(static_cast<Actor::Slot>(j)) == &item)
			{
				std::wstring str = (j == Actor::Weapon ? translate(L"(in hand)", L"(\u0432 \u0440\u0443\u043a\u0430\u0445)") : translate(L"(worn)", L"(\u043d\u0430\u0434\u0435\u0442\u043e)"));
				console->setString(x + name.size() + 1, y, str, Color::DarkGray);
				break;
			}
		}

		if (i == selected)
			console->setColor(x + nameBegin, y, name.size() - nameBegin, 1, Color::DarkViolet);
	}

	if (items.empty())
	{
		std::wstring str = (mode == Normal ? translate(L"Your pack is empty", L"\u0420\u044e\u043a\u0437\u0430\u043a \u043f\u0443\u0441\u0442") : translate(L"You don't have anything appropriate", L"\u041d\u0435\u0442 \u043f\u043e\u0434\u0445\u043e\u0434\u044f\u0449\u0438\u0445 \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u043e\u0432"));
		console->setString(left + (width - str.size()) / 2, top + 1, str, Color::DarkGray);
	}

	if (currentCommand >= 0)
	{
		int x = left + width;
		int y = 1;

		drawRect(x, y, 16, 5);

		for (std::size_t i = 0; i < commands.size(); ++i)
		{
			if (i == currentCommand)
				console->setString(x + 2, y + 1 + i, L"> " + commands[i]);
			else
				console->setString(x + 2, y + 1 + i, L"  " + commands[i]);
		}

		console->setColor(x + 4, y + 1 + currentCommand, commands[currentCommand].size(), 1, Color::DarkViolet);
		drawItemStats(*items[selected], x, y + 6);
	}
}

void Inventory::drawItemStats(const Item& item, int left, int top)
{
	const int width = console->getSize().x - left;
	std::vector<std::wstring> lines;
	const auto add = [&lines](const wchar_t* label, const std::wstring& value)
	{
		lines.emplace_back(std::wstring(label) + L" " + value);
	};
	const auto signedValue = [](int value)
	{
		return (value >= 0 ? L"+" : L"") + std::to_wstring(value);
	};
	const auto dice = [](const std::string& damage)
	{
		std::wstring result(damage.begin(), damage.end());
		std::replace(result.begin(), result.end(), L'x', L'd');
		return result;
	};

	if (item.getCount() > 1)
		add(translate(L"Count", L"\u041a\u043e\u043b-\u0432\u043e"), std::to_wstring(item.getCount()));

	if (!item.isIdentified())
		lines.emplace_back(translate(L"Unidentified", L"\u041d\u0435 \u043e\u043f\u043e\u0437\u043d\u0430\u043d\u043e"));
	else
	{
		switch (item.getType())
		{
		case ItemType::Weapon:
			add(translate(L"To hit", L"\u041a \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u044e"), signedValue(item.getHitPlus()));
			add(translate(L"Bonus damage", L"\u041a \u0443\u0440\u043e\u043d\u0443"), signedValue(item.getDamagePlus()));
			add(translate(L"Base damage", L"\u0411\u0430\u0437\u043e\u0432\u044b\u0439 \u0443\u0440\u043e\u043d"), dice(item.getDamage()));
			if (item.getLaunch() == Weapon::Bow)
				add(translate(L"From bow", L"\u0418\u0437 \u043b\u0443\u043a\u0430"), dice(item.getDamageThrown()));
			else if (item.getDamage() != item.getDamageThrown())
				add(translate(L"Thrown", L"\u041f\u0440\u0438 \u0431\u0440\u043e\u0441\u043a\u0435"), dice(item.getDamageThrown()));
			break;

		case ItemType::Armor:
		{
			const auto& armor = static_cast<const Armor&>(item);
			add(translate(L"Armor bonus", L"\u041a \u0437\u0430\u0449\u0438\u0442\u0435"), signedValue(armor.getEnchantment()));
			add(translate(L"Protection", L"\u0417\u0430\u0449\u0438\u0442\u0430"), std::to_wstring(10 - armor.getArmor()));
			break;
		}

		case ItemType::Ring:
		{
			const wchar_t* label = nullptr;
			switch (item.getWhich())
			{
			case Ring::Protect: label = translate(L"To armor", L"\u041a \u0437\u0430\u0449\u0438\u0442\u0435"); break;
			case Ring::AddStrength: label = translate(L"To strength", L"\u041a \u0441\u0438\u043b\u0435"); break;
			case Ring::AddHit: label = translate(L"To hit", L"\u041a \u043f\u043e\u043f\u0430\u0434\u0430\u043d\u0438\u044e"); break;
			case Ring::AddDamage: label = translate(L"Bonus damage", L"\u041a \u0443\u0440\u043e\u043d\u0443"); break;
			}
			if (label)
				add(label, signedValue(item.getRingPower()));
			break;
		}

		case ItemType::Bomb:
		case ItemType::SmallBomb:
			add(translate(L"Center", L"\u0426\u0435\u043d\u0442\u0440"), item.isSmallBomb() ? L"2d4" : L"3d4");
			add(translate(L"Nearby", L"\u0412\u043e\u043a\u0440\u0443\u0433"), item.isSmallBomb() ? L"1" : L"1d4");
			break;

		case ItemType::Stick:
			add(translate(L"Charges", L"\u0417\u0430\u0440\u044f\u0434\u044b"),
				std::to_wstring(static_cast<const Stick&>(item).getCharges()));
			break;

		default:
			break;
		}
	}

	if (item.isIdentified())
	{
		std::wistringstream words(itemMechanic(item.getType(), item.getWhich()));
		std::wstring word, line;
		while (words >> word)
		{
			if (!line.empty() && line.size() + 1 + word.size() > static_cast<std::size_t>(width - 3))
			{
				lines.push_back(line);
				line.clear();
			}
			if (!line.empty()) line += L' ';
			line += word;
		}
		if (!line.empty()) lines.push_back(line);
	}

	if (lines.empty())
		add(translate(L"Count", L"\u041a\u043e\u043b-\u0432\u043e"), std::to_wstring(item.getCount()));

	drawRect(left, top, width, static_cast<int>(lines.size()) + 2);
	const std::wstring title = translate(L" Stats ", L" \u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b ");
	console->setString(left + (width - static_cast<int>(title.size())) / 2, top, title, Color::Yellow);
	for (const auto& line : lines)
		console->setString(left + 2, ++top, line.substr(0, width - 3));
}

bool Inventory::isClassic() const
{
	return mode == Apply || mode == Drop || mode == Throw;
}

bool Inventory::useEquipment()
{
	if (mode != Normal && mode != Apply)
		return false;
	const auto type = items[selected]->getType();
	if (type != ItemType::Armor && type != ItemType::Weapon && type != ItemType::Ring)
		return false;

	use();
	currentCommand = -1;
	refreshItems();
	if (actor.isDead() || actor.hasFlag(Actor::NoCommand))
		stack->popState();
	playSound(SoundID::Bell);
	return true;
}

void Inventory::use()
{
	Item& item = *items[selected];

	if (mode == Drop)
	{
		drop();
		return;
	}

	else if (mode == Throw || item.isBomb())
	{
		hurl();
		return;
	}

	else if (mode >= IdPotion)
	{
		item.identify();
		getWorld().setPendingIdentification(-1);
		message(L"this is {0}.", { item });
		getWorld().endPlayerTurn();
	}

	else // Use
	{
		if (item.getType() == ItemType::Stick)
		{
			std::make_unique<UseAction>(item)->perform(actor);
			return; // Do no remove this code, Inventory will be destructed after 'perform'
		}

		if (std::make_unique<UseAction>(item)->perform(actor))
			getWorld().endPlayerTurn();
	}
}

void Inventory::drop()
{
	Item& item = *items[selected];

	if (item.dropCheck(actor))
		std::make_unique<DropAction>(item)->perform(actor);

	getWorld().endPlayerTurn();
}

void Inventory::hurl()
{
	Item& item = *items[selected];

	std::make_unique<ThrowAction>(item)->perform(actor);
}
