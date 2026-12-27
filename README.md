# mod-tofu-battlegrounds

Gives the two daily battleground win bonuses separate first wins, so one win no longer uses up both.

<!-- screenshot: The battleground window showing both daily bonuses (docs/mod-tofu-battlegrounds.png) -->

- Random Battleground and Call to Arms, the featured weekend battleground, each pay their own first-win-of-the-day honor and arena points.
- A random game that lands on the Call to Arms battleground pays both.
- The battleground window shows each bonus as taken or open.
- Off by default. Needs `EnablePlayerSettings = 1` in `worldserver.conf`.

## Install

Clone into `modules/` of your AzerothCore source, re-run CMake, and rebuild. Copy `conf/tofu_battlegrounds.conf.dist` to `tofu_battlegrounds.conf`.

MIT License. Part of [Tofu Worldview](https://github.com/Tofu-Worldview-AzerothCore).
