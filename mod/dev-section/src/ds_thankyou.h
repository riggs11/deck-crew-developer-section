/* ds_thankyou.h: made by tools/gen_ty.py (0.3.0rl1b) from the Designer's murals.json (e9a86ff5): do not edit */
#pragma once
typedef struct DsTyUnit { const char* name; uint64_t unit; float x, y, z, yaw; int kind; } DsTyUnit; /* kind 0 ours, 1 the game pillar, 2 the flag (kept moving) */
/* 0.3.0rl1f: the pillars are Code Research's unit copy riggs/dev_section/hub/thankyou/pillar 0xC3AAA00660D1E695 (release-0.3.0-w5c): no package */
#define DS_TY_UNITS 18
static const DsTyUnit kDsTyUnits[DS_TY_UNITS] = {
    {"mural arrowhead", 0x5B7C9F845D29467DULL, 92.0000f, 229.0000f, 0.0000f, 180.0f, 0},
    {"plinth", 0x5CB87A1ED4876539ULL, 92.0000f, 229.0000f, 0.0000f, 180.0f, 0},
    {"mural hellforge", 0xD9AEE6496A629EB7ULL, 77.0000f, 218.0000f, 0.0000f, 180.0f, 0},
    {"pillar (hellforge)", 0xC3AAA00660D1E695ULL, 70.8500f, 219.8160f, -0.0230f, 180.0f, 1},
    {"pillar (hellforge)", 0xC3AAA00660D1E695ULL, 83.1500f, 219.8160f, -0.0230f, 180.0f, 1},
    {"mural deckcrew", 0x54BAB4CAA36F9D6DULL, 107.0000f, 218.0000f, 0.0000f, 180.0f, 0},
    {"pillar (deckcrew)", 0xC3AAA00660D1E695ULL, 100.8500f, 219.8160f, -0.0230f, 180.0f, 1},
    {"pillar (deckcrew)", 0xC3AAA00660D1E695ULL, 113.1500f, 219.8160f, -0.0230f, 180.0f, 1},
    {"mural hd2community", 0x18115A9B76B3E6EEULL, 69.0000f, 204.0000f, 0.0000f, 270.0f, 0},
    {"pillar (hd2community)", 0xC3AAA00660D1E695ULL, 67.1840f, 197.8500f, -0.0230f, 270.0f, 1},
    {"pillar (hd2community)", 0xC3AAA00660D1E695ULL, 67.1840f, 210.1500f, -0.0230f, 270.0f, 1},
    {"mural contentcreators", 0x6E0EE86E9263426EULL, 115.0000f, 208.0000f, 0.0000f, 90.0f, 0},
    {"pillar (contentcreators)", 0xC3AAA00660D1E695ULL, 116.8160f, 212.1500f, -0.0230f, 90.0f, 1},
    {"pillar (contentcreators)", 0xC3AAA00660D1E695ULL, 116.8160f, 203.8500f, -0.0230f, 90.0f, 1},
    {"mural arsenal", 0x1C32048108A64087ULL, 115.0000f, 196.5000f, 0.0000f, 90.0f, 0},
    {"pillar (arsenal)", 0xC3AAA00660D1E695ULL, 116.8160f, 200.6500f, -0.0230f, 90.0f, 1},
    {"pillar (arsenal)", 0xC3AAA00660D1E695ULL, 116.8160f, 192.3500f, -0.0230f, 90.0f, 1},
    {"flag", 0xA4FAC0D2EC7417CAULL, 72.0000f, 193.0000f, 0.0000f, 90.0f, 2},
};
#define DS_TY_BOXES 8
static const DsHwBox kDsTyBoxes[DS_TY_BOXES] = { /* cx, cy, cz (over the walk surface), hl, ht, hh, yaw, pitch, kind, look group (-1) */
    {92.0000f, 229.0000f, 4.7000f, 7.0000f, 0.2500f, 3.5000f, 180.0f, 0.0f, DS_HW_PROP, -1}, /* mural arrowhead */
    {92.0000f, 229.0000f, 0.6000f, 7.5000f, 0.7500f, 0.6000f, 180.0f, 0.0f, DS_HW_PROP, -1}, /* plinth */
    {77.0000f, 218.0000f, 3.5000f, 5.0000f, 0.2500f, 2.5000f, 180.0f, 0.0f, DS_HW_PROP, -1}, /* mural hellforge */
    {107.0000f, 218.0000f, 3.5000f, 5.0000f, 0.2500f, 2.5000f, 180.0f, 0.0f, DS_HW_PROP, -1}, /* mural deckcrew */
    {69.0000f, 204.0000f, 3.5000f, 5.0000f, 0.2500f, 2.5000f, 270.0f, 0.0f, DS_HW_PROP, -1}, /* mural hd2community */
    {115.0000f, 208.0000f, 3.0000f, 3.0000f, 0.2500f, 2.0000f, 90.0f, 0.0f, DS_HW_PROP, -1}, /* mural contentcreators */
    {115.0000f, 196.5000f, 3.0000f, 3.0000f, 0.2500f, 2.0000f, 90.0f, 0.0f, DS_HW_PROP, -1}, /* mural arsenal */
    {72.0000f, 193.0000f, 5.1100f, 0.1000f, 0.1000f, 5.1100f, 90.0f, 0.0f, DS_HW_PROP, -1}, /* flag pole */
};
static const char* const kDsTyBoxNames[DS_TY_BOXES] = {"mural arrowhead", "plinth", "mural hellforge", "mural deckcrew", "mural hd2community", "mural contentcreators", "mural arsenal", "flag pole"};
