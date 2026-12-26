# The Darkness VR, headset run WITH motion-controlled hands. Same as dk_vr_headset.ps1, plus:
# DK_HANDS=1: each controller moves its hand (position, through the game's own hand IK), the PLAYER's only (2026-10-29);
# DK_HANDS_ROT=1: the hands also turn with the controllers, by the pose in dk_hand_pose.txt (the hand poser).
# THE HAND POSER (2026-10-29), all on the controllers: hold B and Y together for 1 second = pose mode (the hands show
# the game's own angle, the game gets no controller input); hold a controller the way its game hand looks and pull
# that trigger = lined up; that hand's stick turns it a little (grip held: the stick rolls it); B + Y for 1 second
# again = pose mode off, saved. With no dk_hand_pose.txt yet the hands keep the game's own angle until lined up.
$env:DK_SBS = "1"
$env:DK_SBS_HOLD = "1"
$env:DK_STEREO_PERIOD = "1"
$env:DK_CAM_EYE = "1.25"
# 2026-10-29: the freeze off for the speed test (Tefa: "Jackie still moves at super speeds"); dk_vr_headset_hands_freeze.ps1 keeps it on
$env:DK_FREEZE = "0"
# 2026-11-28 (port b037): BOTH EYES FROM ONE GAME STEP. The game's draw step runs twice per game step, once per eye, so both eyes
# show the same game moment (the cure for "eye lag") while movement, input and the game's clock are left alone. 0 = off (port b035).
$env:DK_EYES_ONE_STEP = "1"
# 2026-11-28 (port b038): in a level the game's own up / down is steered back to level (the opening's looking-down pose ends by itself)
# and the drawn view never takes the game's pitch or roll: only the head tilts the view. 0 = off. Live: ctl.level / ctl.flat_view
$env:DK_VR_LEVEL = "1"
$env:DK_VR_FLAT_VIEW = "1"
# 2026-11-28 (port b041): AIMING BY THE GUN. In a level, while the hands follow the controllers, shots go where the RIGHT controller points
# (the game's own view angles follow it; the picture stays body + head, walking stays where the head looks). 0 = off (port b040).
# The two trims turn the gun's line against the controller's, in degrees (to the right / upward). Live: aim.gun / aim.trim_yaw / aim.trim_pitch
$env:DK_VR_AIM_GUN = "0"   # 2026-11-28 (port b043): OFF. Worn twice (b041, b042): turning the view angles turns Jackie's whole body. The shot itself must be aimed instead.
$env:DK_VR_AIM_TRIM_YAW = "0"
$env:DK_VR_AIM_TRIM_PITCH = "0"
# 2026-11-28 (port b044): THE SHOT ALONG THE GUN. Found: the pistols' bullets already leave the muzzle along the gun model's barrel
# (never the camera). 2 = every gun's shot is held to its barrel, and the two trims below turn the shot against the barrel,
# in degrees (to the right / upward). 0 = the game's own. 1 = test only. Live: shot.aim / shot.trim_yaw / shot.trim_pitch
$env:DK_VR_SHOT_AIM = "2"
$env:DK_VR_SHOT_TRIM_YAW = "0"
$env:DK_VR_SHOT_TRIM_PITCH = "0"
# 2026-10-29: the screen effects off (Tefa: "motion blur is so blurry")
$env:DK_VR_SCREEN_FX_OFF = "1"
$env:DK_EYE_BY_PACKET = "1"
$env:DK_XR = "1"
# 2026-11-10 (b018): the full headset view. The game builds its own world view this wide (engine degrees, aspect); 0 = its own 86 x 55 degree strip. Live: bridge vars view.fov and view.aspect
$env:DK_VIEW_AUTO = "1"   # fit the view to the headset by itself
# 2026-11-10 (b020): in a level the right stick does not tilt the view (the head does), and the left stick walks where the head looks; 0 = off. Live: ctl.no_pitch / ctl.head_walk
$env:DK_VR_NO_PITCH = "1"
$env:DK_VR_HEAD_WALK = "1"
# 2026-11-10 (b021): menus and films are a screen held in the room, smaller (0.75 of its old size); DK_XR_FLAT_WORLD 0 = stuck to the face as before
$env:DK_XR_FLAT_WORLD = "1"
$env:DK_XR_FLAT_SCALE = "0.75"
$env:DK_VR_NO_AA = "1"   # 2026-11-10 (b023): the console's anti-aliasing off, so every frame is drawn once instead of in three strips; 0 = as before
$env:DK_XR_EYE_LIGHT = "0"   # 2026-11-10: the per-eye brightness log off; it copied both eye pictures off the card every pair (alley 73 -> 81 game frames a second, simulator); 1 = on for a brightness check
$env:DK_XR_HEAD = "1"
$env:DK_XR_HEAD_MIRROR = "0"
$env:DK_HANDS = "1"
$env:DK_HANDS_ROT = "1"
$env:DK_POSER = "1"   # 2026-11-15 (b033): the Hand Poser window's link (vr_hand_poser_link.cpp); writes reframework/data/hand_poser/ beside the exe
# 2026-11-12 (b028): the main menu's MULTIPLAYER line is QUIT (the game's own quit question; vr_menu_quit.cpp). 0 = off.
$env:DK_MENU_QUIT = "1"
# 2026-11-12 (Tefa: "we do need to build a quit button into the main menu"): on the MAIN MENU the game's X (the Quest's B)
# opens the game's own question "Are you sure you want to quit?" NO / YES; YES ends the game cleanly. (The page is in the
# game's menu data; the console menu never linked to it.) The pause menu's X does nothing. A test that sets its own
# DK_DEVMENU_MAIN_CMD (a level jump) keeps it.
if (-not $env:DK_DEVMENU_MAIN_CMD) {
    $env:DK_DEVMENU = "1"
    $env:DK_DEVMENU_MAIN_CMD = "cg_submenu('quit_ask')"
    $env:DK_DEVMENU_GAME_CMD = "noop()"
}
# 2026-11-06 (b013): the headset brightness dial, 1.0 = as the game draws it, 1.1-1.3 = deeper shadows; turn it live with the bridge var xr.gamma
# 2026-12-01 (Tefa: "load me into the level with more ammo"): a hand reload never empties the spare pistol. Testing only.
$env:DK_VR_ENDLESS_AMMO = "1"
$env:DK_XR_GAMMA = "1.0"
# 2026-11-06 (b014): the game's auto exposure, -1 = the game's own, 0 / 1 = force engine+656 bit 0 clear / set; live with the bridge var fx.exposure
$env:DK_VR_EXPOSURE = "0"   # 2026-11-06: the game's auto exposure off; with it on the picture blew out to 83 % white and pumped (simulator)
# 2026-12-02 (b068, DRK-022): the Darkness heads bend away from the hands; live with the bridge var heads.on (0 = off)
# 2026-12-03 (b069): bigger touch balls, the head shies 2.5x the overlap and holds 0.35 s (heads.gain, heads.hold)
# 2026-12-03 (b070, DRK-024): a long gun (shotgun, rifle class) docked with LG aims from the right hand to the left; live two.on (0 = off), two.gun 1 = SMGs of the pistol class too
# 2026-12-03 (b071): the two-hand aim keeps the front grip under the barrel (b070 aimed about 8 degrees low)
# 2026-12-03 (b075, DRK-024): the five long guns (combat + riot shotgun, assault rifle, SMG, tactical) handed to Jackie 4 s into
# every level by the game's own pickup (testing only: the unlock rule). "" = off; "all" = all 14 guns. Live: give.item / give.set
# 2026-12-26 (b106): a start script that set its own list first (dk_vr_headset_mansion.ps1: "all") keeps it.
if (-not $env:DK_GIVE) { $env:DK_GIVE = "long" }
$env:DK_VR_HEADS = "1"
Remove-Item Env:XR_RUNTIME_JSON -ErrorAction SilentlyContinue
$p = Start-Process -FilePath (Join-Path $PSScriptRoot "darknessrecomp.exe") -WorkingDirectory $PSScriptRoot -PassThru
"pid=$($p.Id)"
