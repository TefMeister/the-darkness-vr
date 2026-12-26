# The Darkness VR, headset run straight into a level with everything (2026-12-26, b106, Tefa: "load me into a level with a
# bunch of guns in the inventory and some ammo for each of them", "also can you unlock the darkness powers for me").
# Testing only (the unlock rule), never shipped switched on.
#   - On the MAIN MENU press X (left hand): the developer menu's own level jump loads NY3_Mansion (the beach; B skips the
#     boat film). CONTINUE still loads the saved game as always, and gets the guns and the powers too.
#   - DK_GIVE=all: all 14 guns, 4 s into every level (the game's own pickup). The long guns get spare magazines from the
#     second and third give a few seconds later (dk_ammo.py, or give.set 1 through the bridge with give.select 0).
#   - DK_POWERS=1: every Darkness power and Darkness level 5 (DRK-068; live: give.powers).
# No quit on X in this run: quit from the pause menu (QUIT TO MENU), then the main menu's QUIT line.
$env:DK_DEVMENU = "1"
$env:DK_DEVMENU_MAIN_CMD = 'setgamekey("DEFAULTSPAWNFLAGS","ny3+layer1"); cachecommand("cg_blackloading(); campaignmap(''NY3_Mansion'')"); cg_rootmenu("begin_loadtransform")'
$env:DK_DEVMENU_GAME_CMD = "noop()"
$env:DK_GIVE = "all"
$env:DK_POWERS = "1"
& (Join-Path $PSScriptRoot "dk_vr_headset_hands.ps1")
