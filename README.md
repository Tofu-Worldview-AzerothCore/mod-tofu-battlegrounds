# wow-tofuworld-battlegrounds

AzerothCore module for the Tofu Worldview server (mod-playerbots fork of azerothcore-wotlk, WotLK 3.3.5a). Deployed as `mod-tofu-battlegrounds`.

## What it does

- Random Battleground and Call to Arms each have their own first win of the day. A random game that lands on the Call to Arms battleground pays both bonuses.
- The client's reward display (`GetHolidayBGHonorCurrencyBonuses`) shows the Call to Arms bonus by its own first win.
- `src/TofuBattlegrounds.h` tells other modules which first wins a character has taken.

## Install

1. Put this repo in the deploy set `WoW Projects\modules` under the folder name `mod-tofu-battlegrounds` and rebuild.
2. Copy `tofu_battlegrounds.conf.dist` to `tofu_battlegrounds.conf` in `configs\modules` and set `TofuBattlegrounds.CallToArms.Enable = 1`.

## Data

Character setting `mod-tofu-battlegrounds` index 0 in `character_settings`. No tables and no SQL.
