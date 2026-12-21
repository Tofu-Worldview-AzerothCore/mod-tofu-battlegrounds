// wow-tofuworld-battlegrounds: the Random Battleground and Call to Arms bonuses as two separate daily bonuses.
//
// Stock (Battleground::EndBattleground) pays one bonus when a game is random or its map is this week's Call to Arms, and both share one first-win flag (Player::GetRandomWinner). With TofuBattlegrounds.CallToArms.Enable = 1 the core's flag belongs to the Random Battleground and this file keeps a second one for Call to Arms:
// - A random game on the Call to Arms map pays both bonuses, each by its own flag.
// - A Call to Arms game joined directly pays by the Call to Arms flag and leaves the random one alone. One exception: a second direct win on a day whose random bonus is still open is paid by the core before any hook runs, so it uses the random bonus up. A day never pays more than two first-win bonuses.
//
// Threads: OnBattlegroundAddPlayer and OnBattlegroundEndReward run where the battleground updates and touch only the player they are given.

#include "AllBattlegroundScript.h"
#include "ArenaTeam.h"
#include "Battleground.h"
#include "BattlegroundMgr.h"
#include "Config.h"
#include "DataMap.h"
#include "DatabaseEnv.h"
#include "Formulas.h"
#include "Log.h"
#include "Opcodes.h"
#include "Player.h"
#include "ServerScript.h"
#include "TofuBattlegrounds.h"
#include "World.h"
#include "WorldPacket.h"
#include "WorldScript.h"
#include "WorldSession.h"

#if __has_include("RandomPlayerbotMgr.h")
#include "RandomPlayerbotMgr.h"
#define TOFU_BATTLEGROUNDS_PLAYERBOTS 1
#endif

#include <atomic>

namespace
{
// Character setting (table character_settings): the end of the day (World::GetNextRandomBGResetTime, Unix seconds) in which the character last took the Call to Arms first win. It counts as taken only while it equals the current one, so the daily reset needs no work.
constexpr char const* SETTING_SOURCE = "mod-tofu-battlegrounds";
constexpr uint32 SETTING_CTA_DAY = 0;

// SMSG_BATTLEFIELD_LIST (BattlegroundMgr::BuildBattlegroundListPacket): the battleground's own reward block starts after the battlemaster GUID (8), fromWhere (1), the type (4), and two unknown bytes. It is hasWin (1), win honor (4), win arena points (4), loss honor (4); the client shows it for Call to Arms. The random block after it stays the core's.
constexpr std::size_t LIST_REWARDS = 8 + 1 + 4 + 1 + 1;
constexpr std::size_t LIST_REWARDS_END = LIST_REWARDS + 1 + 4 + 4 + 4;

std::atomic<bool> enabled{false};
std::atomic<bool> logging{false};

// The random flag as it was when the player entered the game, because the core sets it before OnBattlegroundEndReward.
struct EntryState : public DataMap::Base
{
    uint32 day = 0;
    bool randomWinTaken = false;
};

uint32 Today()
{
    return static_cast<uint32>(sWorld->GetNextRandomBGResetTime().count());
}

bool IsServerBot([[maybe_unused]] Player* player)
{
#ifdef TOFU_BATTLEGROUNDS_PLAYERBOTS
    return sRandomPlayerbotMgr.IsRandomBot(player) || sRandomPlayerbotMgr.IsAddclassBot(player);
#else
    return false;
#endif
}

bool CtaTaken(Player* player)
{
    return player->GetPlayerSetting(SETTING_SOURCE, SETTING_CTA_DAY).value == Today();
}

uint32 WinKills(bool taken)
{
    return sWorld->getIntConfig(taken ? CONFIG_BG_REWARD_WINNER_HONOR_LAST : CONFIG_BG_REWARD_WINNER_HONOR_FIRST);
}

uint32 WinArena(bool taken)
{
    return sWorld->getIntConfig(taken ? CONFIG_BG_REWARD_WINNER_ARENA_LAST : CONFIG_BG_REWARD_WINNER_ARENA_FIRST);
}

uint32 LossKills(bool taken)
{
    return sWorld->getIntConfig(taken ? CONFIG_BG_REWARD_LOSER_HONOR_LAST : CONFIG_BG_REWARD_LOSER_HONOR_FIRST);
}

// Pays as the core does: honor through the score (so the scoreboard and Rate.Honor apply), arena points from the core's level on.
void Pay(Battleground* bg, Player* player, uint32 honor, uint32 arena)
{
    if (honor)
        bg->UpdatePlayerScore(player, SCORE_BONUS_HONOR, honor);
    if (arena && player->GetLevel() >= sWorld->getIntConfig(CONFIG_DAILY_RBG_MIN_LEVEL_AP_REWARD))
        player->ModifyArenaPoints(static_cast<int32>(arena));
}

// Gives the random bonus back after a direct Call to Arms win that the core booked on it. The delete is queued behind the core's insert on the same database queue.
void ReopenRandomWin(Player* player)
{
    player->SetRandomWinner(false);
    CharacterDatabase.Execute("DELETE FROM character_battleground_random WHERE guid = {}", player->GetGUID().GetRawValue());
}

class TofuBattlegroundRewards_BattlegroundScript : public AllBattlegroundScript
{
public:
    TofuBattlegroundRewards_BattlegroundScript() : AllBattlegroundScript("TofuBattlegroundRewards_BattlegroundScript", {ALLBATTLEGROUNDHOOK_ON_BATTLEGROUND_ADD_PLAYER, ALLBATTLEGROUNDHOOK_ON_BATTLEGROUND_END_REWARD}) { }

    void OnBattlegroundAddPlayer(Battleground* bg, Player* player) override
    {
        if (!enabled || !bg->isBattleground() || IsServerBot(player))
            return;

        EntryState* entry = player->CustomData.GetDefault<EntryState>(SETTING_SOURCE);
        entry->day = Today();
        entry->randomWinTaken = player->GetRandomWinner();
    }

    void OnBattlegroundEndReward(Battleground* bg, Player* player, TeamId winner) override
    {
        if (!enabled || !bg->isBattleground() || !BattlegroundMgr::IsBGWeekend(bg->GetBgTypeID(true)) || IsServerBot(player))
            return;

        bool const taken = CtaTaken(player);
        bool const won = player->GetBgTeamId() == winner;

        if (bg->IsRandom())
        {
            // The core has paid the random bonus; this is the Call to Arms one on top.
            Pay(bg, player, bg->GetBonusHonorFromKill(won ? WinKills(taken) : LossKills(taken)), won ? WinArena(taken) : 0);
        }
        else if (won && !taken)
        {
            // The core has paid this win by the random flag. A flag set before the daily reset no longer counted.
            EntryState const* entry = player->CustomData.Get<EntryState>(SETTING_SOURCE);
            if (entry && entry->day == Today() && entry->randomWinTaken)
            {
                uint32 const first = bg->GetBonusHonorFromKill(WinKills(false));
                uint32 const last = bg->GetBonusHonorFromKill(WinKills(true));
                Pay(bg, player, first > last ? first - last : 0, WinArena(false) > WinArena(true) ? WinArena(false) - WinArena(true) : 0);
            }
            else
                ReopenRandomWin(player);
        }

        if (won && !taken)
            player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_CTA_DAY, Today());

        if (logging)
            LOG_INFO("module", "TofuBattlegrounds: {} {} the Call to Arms battleground ({}); first Call to Arms win of the day {}, first random win {}.", player->GetName(), won ? "won" : "did not win", bg->IsRandom() ? "random queue, both bonuses" : "joined directly", won && !taken ? "paid now" : taken ? "already taken" : "still open", player->GetRandomWinner() ? "taken" : "still open");
    }
};

// The client learns whether each bonus is still open, and its size, from SMSG_BATTLEFIELD_LIST. The core fills both blocks from its one flag, so the Call to Arms block is rewritten from ours. The stock window and the Journal then both show the truth.
class TofuBattlegroundRewards_ServerScript : public ServerScript
{
public:
    TofuBattlegroundRewards_ServerScript() : ServerScript("TofuBattlegroundRewards_ServerScript", {SERVERHOOK_CAN_PACKET_SEND}) { }

    bool CanPacketSend(WorldSession* session, WorldPacket const& packet) override
    {
        if (packet.GetOpcode() != SMSG_BATTLEFIELD_LIST || !enabled || packet.size() < LIST_REWARDS_END)
            return true;

        Player* player = session ? session->GetPlayer() : nullptr;
        if (!player)
            return true;

        bool const taken = CtaTaken(player);
        // Already right, which is also how the corrected copy sent below passes.
        if ((packet.read<uint8>(LIST_REWARDS) != 0) == taken)
            return true;

        WorldPacket fixed(packet);
        fixed.put<uint8>(LIST_REWARDS, taken ? 1 : 0);
        fixed.put<uint32>(LIST_REWARDS + 1, Acore::Honor::hk_honor_at_level(player->GetLevel(), static_cast<float>(WinKills(taken))));
        fixed.put<uint32>(LIST_REWARDS + 5, WinArena(taken));
        fixed.put<uint32>(LIST_REWARDS + 9, Acore::Honor::hk_honor_at_level(player->GetLevel(), static_cast<float>(LossKills(taken))));
        session->SendPacket(&fixed);
        return false;
    }
};

class TofuBattlegroundRewards_WorldScript : public WorldScript
{
public:
    TofuBattlegroundRewards_WorldScript() : WorldScript("TofuBattlegroundRewards_WorldScript", {WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP}) { }

    void OnAfterConfigLoad(bool reload) override
    {
        enabled = sConfigMgr->GetOption<bool>("TofuBattlegrounds.CallToArms.Enable", false);
        logging = sConfigMgr->GetOption<bool>("TofuBattlegrounds.CallToArms.Log", false);
        if (reload)
            Report();
    }

    void OnStartup() override
    {
        Report();
    }

private:
    static void Report()
    {
        LOG_INFO("server.loading", "TofuBattlegrounds: separate Call to Arms bonus {} (log {}).", enabled ? "on" : "off", logging ? 1 : 0);
        if (enabled && !sWorld->getBoolConfig(CONFIG_PLAYER_SETTINGS_ENABLED))
            LOG_ERROR("server.loading", "TofuBattlegrounds: EnablePlayerSettings is 0, so the Call to Arms first win of the day is forgotten at logout.");
    }
};
}  // namespace

bool TofuBattlegrounds::CallToArmsEnabled()
{
    return enabled;
}

bool TofuBattlegrounds::RandomWinTaken(Player* player)
{
    return player->GetRandomWinner();
}

bool TofuBattlegrounds::CallToArmsWinTaken(Player* player)
{
    return enabled ? CtaTaken(player) : player->GetRandomWinner();
}

void AddSC_tofu_battleground_rewards()
{
    new TofuBattlegroundRewards_BattlegroundScript();
    new TofuBattlegroundRewards_ServerScript();
    new TofuBattlegroundRewards_WorldScript();
}
