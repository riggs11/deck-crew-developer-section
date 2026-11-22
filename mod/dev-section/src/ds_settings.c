#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds_settings.h"

void DsSettingsDefaults(DsSettings* s)
{
    s->auto_route = 1;
    s->god_mode = 1;
    s->freeze_timer = 1;
    s->enemies_off = 1;
    s->strat_free = 1;
    s->floor_items = 1;
    s->ship_wield = 1;
    s->ship_room = 1;
    s->platform = 1;
    s->auto_launch = 0; /* 0.1.4 run cc55bbda: crashed the game (level+0x2D8 NULL after StartTransition); off until fixed */
    s->menu_stratagem = 0;
    s->menu_autoopen = 0;
    s->menu_pads = 0;
    s->ship_keys = 0;
    s->eat_key1 = s->eat_key2 = s->eat_key3 = s->eat_key4 = 0;
    s->ship_callin = 0;
    s->ship_posture = 0;
    s->pod_log = 0; /* 0.2.153cl1: the 0.2.36 test probe, off (cfg pod_log 1) */
    s->ship_unavail = 1;
    s->pelican_probe = 0;
    s->ship_ready = 1;
    s->lobby_zone = 55; /* 0.2.131: 1 + 2 + 4 + 16 + 32 (the lobby walk, the reset, the band event; no idle wait) */
    s->dev_commands = 0; /* 0.2.142: off unless the cfg turns it on (a public build ships without it) */
    s->log_verbose = 0; /* 0.3.0: the release log gate on */
    s->sky_fb = 0; /* 0.3.0: the day sky by id */
    s->ty_corner = 1; /* 0.3.0rl1d */
    s->ty_pillars = 0; /* 0.3.0rl1f: OFF in the shipped build (the default crashed with the colony package; the copy needs release-0.3.0-w5c) */
    s->ty_flag = 1;
    s->ty_flag_sm = 1;
    s->lobby_weapon = 1;
    s->ship_turn = 17;  /* 0.2.131: 1 + 16 (32 / 64 / 128 removed: ship_loco replaces them) */
    s->ship_loco = 1;   /* 0.2.131: the mission's shared locomotion set in mission mode (live OK on 0.2.130: 270 deg, strides) */
    s->slot_sync = 0;
    s->picker_custom = 1; /* 0.2.148: the picker's CUSTOM tab lists the stratagems mods added */
    s->ship_drop = 0;
    s->ship_bit2 = 0;
    s->fx_packages = 15;
    s->hud_packages = 1;
    s->hud_probe = 0; /* 0.2.153cl1: the 0.2.42 test probe, off (cfg hud_probe 1); the HUD hook stays (hud_core) */
    s->hud_core = 2;
    s->hud_input = 1;
    s->hud_extra = 1;
    s->hud_scale = 1;
    s->gate_flags = 0;
    s->comm_wheel = 1;
    s->hud_zone = 1;
    s->hud_zone_hide = 0;
    s->map_gate = 1;
    s->comm_aim = 1;
    s->max_items = 16;
    s->regions_retail = 1; /* 0.2.153t5k7 */
    s->rack2_items = 0;
    s->rack2_pkg_budget = 12;
}

static const char* SkipSpace(const char* p) { while (*p == ' ' || *p == '\t' || *p == '\r') p++; return p; }

/* "0" / "1" / "1.0" / "0.00": decimal digits and one '.', then only spaces. Returns 0/1, or -1 for anything else. */
static int ReadSwitch(const char* p)
{
    p = SkipSpace(p);
    if (*p != '0' && *p != '1') return -1;
    int v = *p++ - '0';
    if (*p == '.')
        for (p++; *p == '0'; p++) {}
    return *SkipSpace(p) ? -1 : v;
}

/* A whole number 0 .. max: decimal digits only, then only spaces. Returns it, or -1 for anything else. */
static int ReadCount(const char* p, int max)
{
    p = SkipSpace(p);
    if (*p < '0' || *p > '9') return -1;
    int v = 0;
    for (; *p >= '0' && *p <= '9'; p++)
        if ((v = v * 10 + (*p - '0')) > max) return -1;
    return *SkipSpace(p) ? -1 : v;
}

int DsSettingsParse(const char* text, DsSettings* s)
{
    int applied = 0;
    if (text && !strncmp(text, "\xEF\xBB\xBF", 3)) text += 3; /* UTF-8 BOM (Notepad "UTF-8 with BOM") */
    for (const char* line = text; line && *line;)
    {
        const char* end = strchr(line, '\n');
        size_t n = end ? (size_t)(end - line) : strlen(line);
        char buf[160];
        if (n >= sizeof buf) n = sizeof buf - 1;
        memcpy(buf, line, n);
        buf[n] = 0;
        line = end ? end + 1 : NULL;

        char* hash = strchr(buf, '#');
        if (hash) *hash = 0;
        char* eq = strchr(buf, '=');
        if (!eq) continue;
        *eq = 0;
        char* name = (char*)SkipSpace(buf);
        for (char* t = eq; t > name && (t[-1] == ' ' || t[-1] == '\t' || t[-1] == '\r'); t--) t[-1] = 0;
        if (!strcmp(name, "rack2_items") || !strcmp(name, "rack2_pkg_budget"))
        {
            int items = !strcmp(name, "rack2_items");
            int count = ReadCount(eq + 1, items ? 24 : 32);
            if (count >= 0) { *(items ? &s->rack2_items : &s->rack2_pkg_budget) = count; applied++; }
            continue;
        }
        if (!strncmp(name, "eat_key", 7) && name[7] >= '1' && name[7] <= '4' && !name[8])
        {
            int slot = ReadCount(eq + 1, 96); /* DS_KEY_SLOTS - 1 */
            int* f[4] = {&s->eat_key1, &s->eat_key2, &s->eat_key3, &s->eat_key4};
            if (slot >= 0) { *f[name[7] - '1'] = slot; applied++; }
            continue;
        }
        if (!strcmp(name, "lobby_weapon"))
        {
            int how = ReadCount(eq + 1, 2); /* 0 the trio only, 1 the immediate attach, 2 the animated request */
            if (how >= 0) { s->lobby_weapon = how; applied++; }
            continue;
        }
        if (!strcmp(name, "ship_turn"))
        {
            int mask = ReadCount(eq + 1, 255); /* a mask: 1 the partition, 2 the mode write, 4 (do not use), 8 word0 bit 2, 16 the rotation profile, 32 / 64 / 128 the locomotion settings */
            if (mask >= 0) { s->ship_turn = mask; applied++; }
            continue;
        }
        if (!strcmp(name, "lobby_zone"))
        {
            /* 0.2.119 (Main): a mask (1 switch, 2 game calls, 4 lobby walk, 8 motion, 16 anim reset); ReadSwitch took
             * only 0 / 1, so every mask above 1 was refused and the default 3 stayed */
            int mask = ReadCount(eq + 1, 255); /* 0.2.124: 32 the speed-band event; 0.2.127: 64 the equipment attach; 0.2.128: 128 the soft switch */
            if (mask >= 0) { s->lobby_zone = mask; applied++; }
            continue;
        }
        if (!strcmp(name, "ship_drop"))
        {
            int mask = ReadCount(eq + 1, 15); /* a mask, not a switch: 1 P1, 4 LZ1, 8 LZ2 (bit 2, the old P2, is ignored) */
            if (mask >= 0) { s->ship_drop = mask; applied++; }
            continue;
        }
        /* 0.2.121 (Backend audit after 0.2.119's lobby_zone): two more non-switches were read with ReadSwitch (0 / 1 only):
         * hud_core is a level 0 / 1 / 2 (2 refused) and hud_zone_hide a 13-bit widget mask (only 0 / 1 taken) */
        if (!strcmp(name, "hud_core"))
        {
            int level = ReadCount(eq + 1, 2); /* 0 off, 1 build and layout, 2 also shown */
            if (level >= 0) { s->hud_core = level; applied++; }
            continue;
        }
        if (!strcmp(name, "hud_zone_hide"))
        {
            int mask = ReadCount(eq + 1, 0x1FFF); /* bit i = kZoneWidget[i], 13 widgets */
            if (mask >= 0) { s->hud_zone_hide = mask; applied++; }
            continue;
        }
        if (!strcmp(name, "max_items"))
        {
            int count = ReadCount(eq + 1, DS_MAX_ITEMS_LIMIT);
            if (count >= 0) { s->max_items = count; applied++; }
            continue;
        }
        if (!strcmp(name, "fx_packages"))
        {
            int mask = ReadCount(eq + 1, 15); /* a 4-bit mask, not a switch */
            if (mask >= 0) { s->fx_packages = mask; applied++; }
            continue;
        }
        int v = ReadSwitch(eq + 1);
        if (v < 0) continue;
        if (!strcmp(name, "auto_route")) { s->auto_route = v; applied++; }
        else if (!strcmp(name, "god_mode")) { s->god_mode = v; applied++; }
        else if (!strcmp(name, "freeze_timer")) { s->freeze_timer = v; applied++; }
        else if (!strcmp(name, "enemies_off")) { s->enemies_off = v; applied++; }
        else if (!strcmp(name, "strat_free")) { s->strat_free = v; applied++; }
        else if (!strcmp(name, "floor_items")) { s->floor_items = v; applied++; }
        else if (!strcmp(name, "dev_commands")) { s->dev_commands = v; applied++; }
        else if (!strcmp(name, "ship_wield")) { s->ship_wield = v; applied++; }
        else if (!strcmp(name, "ship_room")) { s->ship_room = v; applied++; }
        else if (!strcmp(name, "platform")) { s->platform = v; applied++; }
        else if (!strcmp(name, "auto_launch")) { s->auto_launch = v; applied++; }
        else if (!strcmp(name, "menu_stratagem")) { s->menu_stratagem = v; applied++; }
        else if (!strcmp(name, "menu_autoopen")) { s->menu_autoopen = v; applied++; }
        else if (!strcmp(name, "ship_callin")) { s->ship_callin = v; applied++; }
        else if (!strcmp(name, "menu_pads")) { s->menu_pads = v; applied++; }
        else if (!strcmp(name, "ship_keys")) { s->ship_keys = v; applied++; }
        else if (!strcmp(name, "ship_posture")) { s->ship_posture = v; applied++; }
        else if (!strcmp(name, "pod_log")) { s->pod_log = v; applied++; }
        else if (!strcmp(name, "ship_unavail")) { s->ship_unavail = v; applied++; }
        else if (!strcmp(name, "pelican_probe")) { s->pelican_probe = v; applied++; }
        else if (!strcmp(name, "ship_ready")) { s->ship_ready = v; applied++; }
        /* lobby_zone: a mask, read above (0.2.119) */
        else if (!strcmp(name, "slot_sync")) { s->slot_sync = v; applied++; }
        else if (!strcmp(name, "picker_custom")) { s->picker_custom = v; applied++; }
        else if (!strcmp(name, "ship_loco")) { s->ship_loco = v; applied++; }
        else if (!strcmp(name, "ship_bit2")) { s->ship_bit2 = v; applied++; }
        else if (!strcmp(name, "hud_packages")) { s->hud_packages = v; applied++; }
        else if (!strcmp(name, "hud_probe")) { s->hud_probe = v; applied++; }
        /* hud_core: a level, read above (0.2.121) */
        else if (!strcmp(name, "hud_input")) { s->hud_input = v; applied++; }
        else if (!strcmp(name, "hud_extra")) { s->hud_extra = v; applied++; }
        else if (!strcmp(name, "hud_scale")) { s->hud_scale = v; applied++; }
        else if (!strcmp(name, "gate_flags")) { s->gate_flags = v; applied++; }
        else if (!strcmp(name, "comm_wheel")) { s->comm_wheel = v; applied++; }
        else if (!strcmp(name, "hud_zone")) { s->hud_zone = v; applied++; }
        /* hud_zone_hide: a mask, read above (0.2.121) */
        else if (!strcmp(name, "map_gate")) { s->map_gate = v; applied++; }
        else if (!strcmp(name, "comm_aim")) { s->comm_aim = v; applied++; }
        else if (!strcmp(name, "regions_retail")) { s->regions_retail = v; applied++; } /* 0.2.153t5k7 */
        else if (!strcmp(name, "log_verbose")) { s->log_verbose = v; applied++; } /* 0.3.0 */
        else if (!strcmp(name, "sky_fb")) { s->sky_fb = v; applied++; } /* 0.3.0 */
        else if (!strcmp(name, "ty_corner")) { s->ty_corner = v; applied++; } /* 0.3.0rl1d */
        else if (!strcmp(name, "ty_pillars")) { s->ty_pillars = v; applied++; } /* 0.3.0rl1d */
        else if (!strcmp(name, "ty_flag")) { s->ty_flag = v; applied++; } /* 0.3.0rl1d */
        else if (!strcmp(name, "ty_flag_sm")) { s->ty_flag_sm = v; applied++; } /* 0.3.0rl1d */
    }
    return applied;
}

int DsSettingsLoad(const char* path, DsSettings* s)
{
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    enum { kMax = 65536 }; /* whole file up to 64 KB; a longer file is cut at the last full line */
    char* text = malloc(kMax);
    if (!text) { fclose(f); return 0; }
    size_t n = fread(text, 1, kMax - 1, f);
    int more = fgetc(f) != EOF;
    fclose(f);
    if (more)
        while (n && text[n - 1] != '\n') n--;
    text[n] = 0;
    DsSettingsParse(text, s);
    free(text);
    return 1;
}
