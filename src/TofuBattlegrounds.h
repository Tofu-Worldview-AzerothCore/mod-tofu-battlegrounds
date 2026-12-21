// What other modules may ask mod-tofu-battlegrounds. Include it behind __has_include("TofuBattlegrounds.h").

#ifndef TOFU_BATTLEGROUNDS_H
#define TOFU_BATTLEGROUNDS_H

class Player;

namespace TofuBattlegrounds
{
// True while the separate Call to Arms bonus is on (conf TofuBattlegrounds.CallToArms.Enable).
bool CallToArmsEnabled();

// Whether the character has taken today's first-win bonus of the Random Battleground. Same as Player::GetRandomWinner.
bool RandomWinTaken(Player* player);

// Whether the character has taken today's first-win bonus of the Call to Arms battleground. With the feature off it is the core's one shared flag. World thread, or the character's own map thread.
bool CallToArmsWinTaken(Player* player);
}  // namespace TofuBattlegrounds

#endif
