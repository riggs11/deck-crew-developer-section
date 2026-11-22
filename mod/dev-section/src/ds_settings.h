/* dev_section.cfg in the mod's folder: "name = value" lines, '#' comments. Read when the game starts.
 * No HellForge calls here (offline tests link this file). */
#ifndef DS_SETTINGS_H
#define DS_SETTINGS_H

#define DS_MAX_ITEMS_LIMIT 59 /* the 36 support weapons + 23 backpacks of the full floor */

typedef struct DsSettings
{
    int auto_route;     /* 1 (default): game loads -> test mission with no input (0.1.0: logs and read-only checks) */
    int god_mode;       /* 1 (default): no damage to the local Helldiver */
    int freeze_timer;   /* 1 (default): the mission timer is frozen */
    int enemies_off;    /* 1 (default): no enemies */
    int strat_free;     /* 1 (default): loadout stratagems with no cooldown and unlimited uses */
    int floor_items;    /* 1 (default): support weapons and backpacks lie on the floor as pickups */
    int ship_wield;     /* 1 (default, 0.1.2): every weapon may be held on the ship (allow_wield_on_ship = 1) */
    int ship_room;      /* 1 (default, 0.2.0): the dev room is the ship: no launch, weapons held and firing there */
    int platform;       /* 1 (default, 0.1.8): a checker platform spawned under the Helldiver where it lands */
    int auto_launch;    /* 0 (default since the 0.1.4 crash; 1 in 0.1.3-0.1.4): once per session, 10 s on the ship, solo host: launch a mission by itself */
    int menu_stratagem; /* 0 (default, parked): the "Dev Terminal" stratagem; its beacon opens the menu */
    int ship_callin;    /* 0 (default, 0.2.23 test): on the ship a matched stratagem code calls the Mortar Sentry in from code */
    int menu_autoopen;  /* 0 (default, parked): the menu opens once, on the local player's first spawn in a mission */
    int menu_pads;      /* 0 (default until Q1/Q2 are proven in game): walk-on pads behind the spawn open the Armory, Loadout, war table */
    int rack2_items;    /* rack 2 (Frontend): primaries, secondaries, grenades behind the Helldiver, 0 .. 24 (0 off) */
    int rack2_pkg_budget; /* new packages rack 2 may ask HellForge for, 0 .. 32 (default 12) */
    int ship_keys;      /* 0 (default): 1 = the ship UI keys probe (KEYS lines) and eat_key1..4 eaten while on the ship */
    int eat_key1, eat_key2, eat_key3, eat_key4; /* context-0 action slots to eat (1 .. 96; 0 none): from the KEYS probe */
    int ship_posture;   /* 0 (default, 0.2.32 test): on the ship, crouch / prone / stand send their animation event (ship-anim.md s.8) */
    int pod_log;        /* 0 (0.2.153cl1; 1 in the 0.2.36 test build): PODLOG lines, a call-in's spawns and positions on the ship */
    int ship_unavail;   /* 1 (default, 0.2.92): on the ship the HUD's availability test 0x66CDB0 skips its two ship refusals (no UNAVAILABLE) */
    int ship_bit2;      /* 0 (default; refuted as the gate by the 0x6A2E94 jump target, kept switchable): row2 +0x78 bit 2 cleared on the ship for Pelican deliveries */
    int ship_drop;      /* 0 (code default; 13 in the shipped cfg): a mask, on the ship: 1 = P1 0x6AA1C0 -> 1, 4 = LZ1, 8 = LZ2 the drop-point solver's own success tail (a Pelican delivery's beacon is removed at 0x6A8BFF otherwise) */
    int ship_loco;      /* 1 (default, 0.2.131): in mission mode the Helldiver's PRIVATE locomotion settings (the ship's posture set: record 0 = bridge) get the SHARED set a mission uses (record 0 = stand), all 0x1210 bytes, read back; the ship copy back in the lobby / on leaving. 0 = off */
    int slot_sync;      /* 0 (default, 0.2.110): no 0x66FBF0 (rpc_sync_stratagems) after our slot writes; its local apply rebuilds the block and the ship return then refilled nothing (Code Research round 20). 1 = sync (co-op later) */
    int picker_custom;  /* 1 (default, 0.2.148): the stratagem picker's CUSTOM tab lists the stratagems mods added (HellForge's content list, each row read back); 0 = the tab stays empty */
    int dev_commands;   /* 0 (default, 0.2.142 release gate): the CMD channel's dev / probe / capture commands refuse; 1 in our dev_section.cfg */
    int lobby_weapon;   /* 1 (default, 0.2.129): how the weapon goes to the sling / the hand on a zone switch: 0 = the trio only (SwitchWeapon + 0xBEB660 + 0x8353F0); 1 = also the immediate equipment attach 0x8C0280 (sling in the lobby; the hand if no draw came in the mission); 2 = the player's own animated request 0x8C0E90 (holster_primary / draw_primary) */
    int ship_turn;      /* 17 (default, 0.2.131: 1 + 16; 32 / 64 / 128 REMOVED, they wrote records of the wrong posture set: ship_loco replaces them), a mask: 1 = in platform mission mode the Helldiver's motion record joins MotionManager's MoveObject partition (the body turns with the camera, as in a mission), back out in the lobby and on leaving the ship; 2 = also its 0xA4 record's mode +0x84 = 1 when it stays 5; 4 = DO NOT USE (0.2.119: AvatarManager+0x53E6E0 is module 0x77, the HELLPOD SEQUENCE, not a turn feeder: starting it moved the Helldiver to the hellpods, hid it and showed ACQUIRED FRAG, live twice; the code is kept, off); 8 (off by default) = also clear avatar word0 bit 2 (+0x53E880, set only on the platform) in mission mode, put back in the lobby and on leaving; 16 (off by default, 0.2.117) = the RotationManager record's mission profile (+0x30 turn limit, +0x40 / +0x44 turn rates) and its heading feeder in mission mode, the ship's values back in the lobby / on leaving; 32 (off by default, 0.2.123) = the mission's locomotion settings in the Helldiver's table T (turn-in-place threshold +0x119C / +0x11A4 133, posture [2] aim-follow), only a private T; 64 = also +0x1204 / +0x1170 / +0x1174; 128 = allow a SHARED T (ship-only, solo; restored); 0 = off */
    int lobby_zone;     /* 55 (default, 0.2.131: 1 + 2 + 4 + 16 + 32), a mask: 1 = in the dev room's pad section (the lobby zone) the mission set goes vanilla, the rest of the ship keeps it; 2 = also the game's own calls on each switch (holster / re-equip SwitchWeapon 0x9AAA50, the stance override); 4 (off by default) = the lobby walk: the bridge event 0x712947D6 in the lobby (its aim layers 3 / 21 have no exit but dead: mission aiming stays broken after it until a reset); 128 (off by default, 0.2.128) = the soft switch: the bridge / the reset wait until layer 0 reads idle (59 / 0) or 3 s, so the graph is not hit mid-stride; 64 = unused since 0.2.129 (the weapon's attach is cfg lobby_weapon now); 32 (0.2.134) = the band re-send: for 0.6 s after the bridge / the reset, while the Helldiver moves and layer 0 still sits in its entry state, locomotion L+0 is cleared so the game re-sends its own speed-band event (no sliding in a standing pose); 16 (off by default, 0.2.117) = on mission entry after a lobby bridge, the game's own anim state-machine reset for the Helldiver first (layers 3 / 21 out of Bridge), then bridge_exit + stand; 0 = the mission set everywhere on the ship (0.2.110) */
    int ship_ready;     /* 1 (default): with ship_unavail, also skip 0x66CDB0's every-player-ready test (E4, 0x66CEF4) on the ship */
    int pelican_probe;  /* 0 (default): 1 = PELPROBE lines, a Pelican (delivery 3) call-in on the ship gate by gate (log only) */
    int fx_packages;    /* 15 (0.2.40): mission packages held on the ship; bit 0 effects_mission, 1 effects_generated, 2 effects_base, 3 loadout_shared */
    int hud_packages;   /* 1 (0.2.42): ui_mission and atlas_mission (the mission HUD's art) held on the ship */
    int hud_probe;      /* 0 (0.2.153cl1; 1 in the 0.2.42 test build): HUDPROBE lines, which early exit stops the mission HUD update on the ship */
    int hud_core;       /* 2 (0.2.43): the mission HUD core built on the ship; 0 off, 1 build and layout, 2 also shown */
    int hud_input;      /* 1 (0.2.46): on the ship the HUD frame also runs the mission HUD core's input update (the stratagem list) */
    int hud_extra;      /* 1 (0.2.47): on the ship the update's detour also runs the mission HUD core's 0x12EB460 (map, wheels: GUESS) */
    int hud_scale;      /* 1 (0.2.47): the HUD scale applied to the core after the build, 0x12EC800, as the HUD setup does */
    int gate_flags;     /* 0 (0.2.48): 1 = also bypass the avatar-flag tests of CanAim / CanFire / stratagem mode (0.2.9-0.2.47 did; it broke the held-R wheel) */
    int comm_wheel;     /* 1 (0.2.48): on the ship the held-Q communication wheel opens and closes (two state-4 tests) */
    int hud_zone;       /* 1 (0.2.49): in the dev room the pad section shows the lobby HUD only, the rest of the platform the mission HUD only */
    int hud_zone_hide;  /* 0 (0.2.49): bit i = outside the pad section also hide ship widget kZoneWidget[i] (a trial switch) */
    int map_gate;       /* 1 (0.2.50): on the ship the map key opens and closes the mini-map (two state-3 tests) */
    int comm_aim;       /* 1 (0.2.51): on the ship a Q tap asks for its aim ray (one state-4 test): the ping */
    int max_items;      /* floor_items places at most this many, 0 .. DS_MAX_ITEMS_LIMIT (default 16: the first rack) */
    int ty_corner;      /* 1 (default, 0.3.0rl1d): the thank-you corner; 0 = not placed (the crash bisect) */
    int ty_pillars;     /* 0 (default, 0.3.0rl1f): no pillars, the 5 name murals on the floor; 1 = the 10 pillars (the unit copy 0xC3AAA00660D1E695, no package), the murals 1 m up on them */
    int ty_flag;        /* 1 (default, 0.3.0rl1d): the thank-you flag unit; 0 = not spawned (the crash bisect) */
    int ty_flag_sm;     /* 1 (default, 0.3.0rl1d): the flag handed to KEEPMOVE (its state machine kept moving); 0 = spawned, not kept moving */
    int sky_fb;         /* 0 (default, 0.3.0): the release dome is the game's day sky by id; 1 = our generated sky (proc_day) */
    int log_verbose;    /* 0 (default, 0.3.0): the release log gate (ds_loggate.h); 1 = every line, as before 0.3.0 */
    int regions_retail; /* 1 (default, 0.2.153t5k7): the regions build asks the sectors' retail stamp packages (~2 GB; only the copies' fallback); 0 = not */
} DsSettings;

void DsSettingsDefaults(DsSettings* s);
/* Applies the text's known lines over *s (switches other than 0/1 and numbers out of range are ignored). Returns the
 * lines it applied. */
int DsSettingsParse(const char* text, DsSettings* s);
/* Reads the file at path into *s (missing: *s unchanged). Returns 1 read, 0 not found. */
int DsSettingsLoad(const char* path, DsSettings* s);

#endif
