/* 0.2.152b the TARGET DEPLOYMENT console's tables (Backend; Code Research ranges-research.md 4 / 7.3, VERIFIED rows only).
 * Per faction: the packages that go first (textures / effects), then each type's entity and its own packages (the
 * smallest that holds its unit, then the others named there). The Terminids are 0.2.149's kDsHubPkgTypes (ds_hub.h).
 * Left out: the "not found" rows (no unit by entity or name), the _assassinate Devastators, the SEAF civilian, and
 * 7a3637cd33a54e4c cha_seaf (not an entity type, 7.3: the shared unit). A type whose packages load but whose unit's
 * can_get stays 0 is refused at SPAWN with a FAIL line (the same rule as pkgstep). */
#ifndef DS_RCONSOLE_H
#define DS_RCONSOLE_H
#include <stdint.h>

enum { DS_RC_TERMINIDS, DS_RC_AUTOMATONS, DS_RC_ILLUMINATE, DS_RC_SEAF, DS_RC_FACTIONS };
static const char* const kDsRcFactionName[DS_RC_FACTIONS] = {"TERMINIDS", "AUTOMATONS", "ILLUMINATE", "SUPER EARTH"};
#define DS_RC_PKG_BASE_FACTION 0xF6FB08CC02D24255ULL
/* the faction packages, loaded first (0 ends a list); the Terminids' are kDsHubTexPkgs (bugs, effects_bugs) */
static const uint64_t kDsRcFactionPkgs[DS_RC_FACTIONS][3] = {
    {0, 0, 0},
    {DS_RC_PKG_BASE_FACTION, 0xFDF011DAECF24312ULL /* cyborgs */, 0xC82197FE7045AD5EULL /* effects_cyborgs */},
    {DS_RC_PKG_BASE_FACTION, 0x046D4441A6DAE0A9ULL /* illuminate */, 0x8801ED6613674D22ULL /* effects_illuminate */},
    {DS_RC_PKG_BASE_FACTION, 0x85B0CF6C769F8AABULL /* seaf */, 0},
};

typedef struct DsRcType { int faction; const char* name; uint64_t res; uint64_t pkg[3]; } DsRcType;
#define RC_TROOPER {0xBB2633EC2B4E2F86ULL, 0xF042CBA420E65B59ULL, 0x7F37F5671F6CDBB5ULL}
#define RC_RAIDER {0x9DEDBFC1B397D535ULL, 0x769EE339C8CA621BULL, 0x69C66EFE95DECAF0ULL}
#define RC_DEVASTATOR {0x4BEC69547A558869ULL, 0x9F90636BDB863B77ULL, 0x1FF5CB1FC2FE055BULL}
#define RC_HULK {0x0C2855D1E8317B28ULL, 0x086E54BC88865DE2ULL, 0xEDA39E568AD5F302ULL}
#define RC_TANK {0x063A5B895ED482E6ULL, 0x1A3DC966179BD5A4ULL, 0x8E9247646CCEA917ULL}
#define RC_VOTELESS {0x6502C77F9595FBC2ULL, 0, 0}
#define RC_SEAF_VARIANT {0x792B2A2BA11AE85DULL, 0x6EB59430A00A525CULL, 0} /* GUESS: the cha_seaf unit's package */
static const DsRcType kDsRcTypes[] = {
    /* Automatons */
    {DS_RC_AUTOMATONS, "Trooper", 0x64BA5F030B114EC1ULL, RC_TROOPER},
    {DS_RC_AUTOMATONS, "Raider", 0x4019623142351CB6ULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Marauder", 0x0002BA767DF856F3ULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Brawler", 0xD8CBC4A807A6D035ULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Assault Raider", 0x856E9710E45E760FULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Scout Raider", 0x30CF04B2EC8C9BD4ULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Pyro Trooper", 0x82A87AD8D595B2BAULL, RC_RAIDER},
    {DS_RC_AUTOMATONS, "Commissar", 0xA71AAFD82C6EBC92ULL, {0xEADA82FBE2B1A689ULL, 0, 0}},
    {DS_RC_AUTOMATONS, "Berserker", 0xA6A68D8AF177F3A1ULL, {0xA96722ADB4B2C43AULL, 0x62540171A97848CFULL, 0}},
    {DS_RC_AUTOMATONS, "Devastator", 0xAE63E525853D7044ULL, RC_DEVASTATOR},
    {DS_RC_AUTOMATONS, "Heavy Devastator", 0xB92435FBF60F0748ULL, RC_DEVASTATOR},
    {DS_RC_AUTOMATONS, "Rocket Devastator", 0x9647B00CC3A9D36FULL, RC_DEVASTATOR},
    {DS_RC_AUTOMATONS, "Jump Devastator", 0xBE743B2FAA3A6E26ULL, RC_DEVASTATOR},
    {DS_RC_AUTOMATONS, "Conflagration Devastator", 0xE0353177F1329573ULL, RC_DEVASTATOR},
    {DS_RC_AUTOMATONS, "Hulk (assault)", 0x3E0537D606438FEAULL, RC_HULK},
    {DS_RC_AUTOMATONS, "Hulk (suppressor)", 0x137988CEA16458F7ULL, RC_HULK},
    {DS_RC_AUTOMATONS, "Hulk Obliterator", 0x1E66EE1F6F7FD00EULL, RC_HULK},
    {DS_RC_AUTOMATONS, "Rusher", 0x746A7F3BEDA32699ULL, {0x5E47518596F8175DULL, 0, 0}},
    {DS_RC_AUTOMATONS, "Scout Strider", 0xF8131632AA867107ULL, {0x2C8D8CC831D0C732ULL, 0x094394C2A2C22F36ULL, 0}},
    {DS_RC_AUTOMATONS, "War Strider", 0xEF570293245A17C2ULL, {0x031C90406564341BULL, 0, 0}},
    {DS_RC_AUTOMATONS, "Tank (heavy cannon)", 0x53D8919D7B8ABD67ULL, RC_TANK},
    {DS_RC_AUTOMATONS, "Shredder Tank", 0xC6449FFD9EA3779CULL, RC_TANK},
    {DS_RC_AUTOMATONS, "Barrager Tank", 0x63DF3D07B7424588ULL, RC_TANK},
    {DS_RC_AUTOMATONS, "Factory Strider", 0xBC242702FB46B7E7ULL, {0xB9A08B6AB841D83EULL, 0, 0}},
    {DS_RC_AUTOMATONS, "Gunship", 0x282EB766C1FFA6A1ULL, {0x27CB3DF21F6599FDULL, 0, 0}},
    /* Illuminate */
    {DS_RC_ILLUMINATE, "Voteless", 0x78E1497571012C47ULL, RC_VOTELESS},
    {DS_RC_ILLUMINATE, "Voteless (2)", 0x0ADC9F9173AD8E1DULL, RC_VOTELESS},
    {DS_RC_ILLUMINATE, "Voteless (3)", 0x44458A2C52B002FBULL, RC_VOTELESS},
    {DS_RC_ILLUMINATE, "Overseer", 0xDA40BB347C7447F2ULL, {0xCD552726E679D434ULL, 0x9230AE99F0EE6C03ULL, 0}},
    {DS_RC_ILLUMINATE, "Elevated Overseer", 0x604A794EC45BB820ULL, {0x71B78F82C6D9FCE5ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Crescent Overseer", 0xE8F19A0AA958E46DULL, {0x2DEFBEE4485F3CE0ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Watcher", 0xAC60E78435098C9DULL, {0x046D4441A6DAE0A9ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Fleshmob", 0x67DC32DCA4F02D33ULL, {0xE7765EEF5F60ACEAULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Veracitor", 0x20B9C7734DAEAD65ULL, {0x687D548654B91BE6ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Gatekeeper", 0x453FE22C634EB30FULL, {0xB97DF541A966620AULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Obtruder", 0x34DFD23365472E9EULL, {0x864114866D6B24EBULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Crusher", 0x905809A4C28D8A45ULL, {0x6A9745893EC68156ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Wretch", 0xCC188F0C80505C6CULL, {0x8CC398A6C1E8C051ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Harvester", 0x965EAE5A51ACDD4AULL, {0xE272B117610FC8A0ULL, 0xAF77305E19308F7BULL, 0}},
    {DS_RC_ILLUMINATE, "Stingray", 0x19E18B46EC55D94AULL, {0x046D4441A6DAE0A9ULL, 0, 0}},
    {DS_RC_ILLUMINATE, "Leviathan", 0xF22D027B37BEF107ULL, {0xDD43EBBA60A66968ULL, 0, 0}},
    /* Super Earth: the battlefront SEAF (75f7e96af7dcd303, its own package; the lead's 7.3 fix) and its variants */
    {DS_RC_SEAF, "SEAF Trooper", 0x75F7E96AF7DCD303ULL, {0x792B2A2BA11AE85DULL, 0, 0}},
    {DS_RC_SEAF, "SEAF Leader", 0xBCFC57848F206106ULL, RC_SEAF_VARIANT},
    {DS_RC_SEAF, "SEAF Medic", 0x14453B8FCB040099ULL, RC_SEAF_VARIANT},
    {DS_RC_SEAF, "SEAF Specialist", 0xBFB5C88D557595D8ULL, RC_SEAF_VARIANT},
    {DS_RC_SEAF, "SEAF Trooper (2)", 0x6B22AE8E5F669D4FULL, RC_SEAF_VARIANT},
    {DS_RC_SEAF, "SEAF Trooper (3)", 0xA00331F24DEEF2EEULL, RC_SEAF_VARIANT},
    {DS_RC_SEAF, "SEAF Trooper (4)", 0x548136F66F5C9B5CULL, RC_SEAF_VARIANT},
};
#define DS_RC_TYPES ((int)(sizeof kDsRcTypes / sizeof kDsRcTypes[0]))

/* 0.2.152k1 (Code Research ranges-research.md 8.4): no PASSIVE for these until `ebehave` is proven in game: flyers, jumpers,
 * champions and vehicles run behaviours of their own that move them and may put their mask back (the Elevated Overseer
 * VERIFIED in 0.2.152; the rest GUESS by kind). The console greys PASSIVE for them; the host refuses it too */
static const uint64_t kDsRcPassiveGrey[] = {
    0x604A794EC45BB820ULL /* Elevated Overseer */, 0xE8F19A0AA958E46DULL /* Crescent Overseer */, 0xAC60E78435098C9DULL /* Watcher */,
    0x19E18B46EC55D94AULL /* Stingray */, 0xF22D027B37BEF107ULL /* Leviathan */, 0x965EAE5A51ACDD4AULL /* Harvester */, 0x282EB766C1FFA6A1ULL /* Gunship */,
    0xBE743B2FAA3A6E26ULL /* Jump Devastator */, 0x856E9710E45E760FULL /* Assault Raider */, 0xBC242702FB46B7E7ULL /* Factory Strider */,
    0xEF570293245A17C2ULL /* War Strider */, 0xF8131632AA867107ULL /* Scout Strider */, 0x9076EEED17FCEE35ULL /* Reinforced Scout Strider */,
    0x53D8919D7B8ABD67ULL /* Tank (heavy cannon) */, 0xC6449FFD9EA3779CULL /* Shredder Tank */, 0x63DF3D07B7424588ULL /* Barrager Tank */,
    0xD37E8D120D2836E3ULL /* Fabricator */, 0x30F2DEE2333F227AULL /* jammer */,
};
static inline int DsRcPassiveGrey(uint64_t res)
{
    for (unsigned i = 0; i < sizeof kDsRcPassiveGrey / sizeof kDsRcPassiveGrey[0]; i++) if (res && kDsRcPassiveGrey[i] == res) return 1;
    return 0;
}

#endif
