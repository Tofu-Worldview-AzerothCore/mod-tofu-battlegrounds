// wow-tofuworld-battlegrounds: script loader. Deployed as mod-tofu-battlegrounds.
// The core calls Add<folder name with '-' replaced by '_'>Scripts() for each module folder in C:\azerothcore\modules.

void AddSC_tofu_battleground_rewards();

void Addmod_tofu_battlegroundsScripts()
{
    AddSC_tofu_battleground_rewards();
}
