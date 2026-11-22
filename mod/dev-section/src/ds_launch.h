/* auto_launch (Backend proposal): route A's one variable. On the ship after boot, as the solo host, pick record 0 of
 * the galaxy's mission list and call the game's StartTransition(LocalUser, 3), the call the launch cutscene callbacks
 * make (Code Research s.5). Decision, verdict and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_LAUNCH_H
#define DS_LAUNCH_H

#include <stddef.h>
#include <stdint.h>

#define DS_LAUNCH_SETTLE 10.0f      /* s on the ship before acting (run 1d8c5694: the ship settled within 1 s) */
#define DS_LAUNCH_MARK_WAIT 2.0f    /* s for block +0xD28 (= LocalUser +0x166D8) to read 3 after the call */
#define DS_LAUNCH_PREPARE_WAIT 30.0f /* s for Ship -> PrepareMission (the run: 7.4 s after +0x166D8 became 3) */
#define DS_LAUNCH_MISSION_WAIT 120.0f /* s for PrepareMission -> Mission (the run: 11.9 s) */
#define DS_LAUNCH_ROWS 162u

/* Everything read before acting; -1 / 0 where a read failed (the decision then waits or refuses). */
typedef struct DsLaunchInputs
{
    uint32_t state;
    float ship_seconds;      /* time in state 3 this visit */
    int players;             /* PlayerManager +0x84 (-1 not read) */
    int host;                /* block +0x18 (LocalUser +0x159C8; Khi's host flag), -1 not read */
    int guard_ok;            /* LocalUser +0xB3A8 == 0 or == +0xB398 (StartTransition's own guard), -1 not read */
    int transition;          /* block +0x1C (0 idle on the ship in both runs), -1 not read */
    int requested;           /* block +0xD28 = LocalUser +0x166D8 (3 once a launch is asked), -1 not read */
    int destination;         /* block +0xD2C = LocalUser +0x166DC (2 on the ship), -1 not read */
    int load_phase;          /* Game +0xDA9E8 (0 idle), -1 not read */
    int presenter;           /* MenuStates +0x4294 (0 no menu), -1 not read */
    int code_ok;             /* every code_matches site OK */
    uint32_t count;          /* galaxy +0xFFC08 */
    int record_read;         /* record 0 read */
    uint32_t key_a, key_b;   /* record 0 +0x2C / +0x3C (the pick's +0x17A2A4 / +0x17A2A8) */
    uint32_t row;            /* record 0 +0x30 (< 162) */
    uint32_t pick_a;         /* galaxy +0x17A2A4 now (0xFFFFFFFF = no pick, as at the title / ship in both runs) */
} DsLaunchInputs;

typedef enum DsLaunchAction { DS_LAUNCH_WAIT, DS_LAUNCH_GO, DS_LAUNCH_REFUSE } DsLaunchAction;

/* WAIT (not yet: settling, a menu open, the game busy), GO, or REFUSE (never this session: not host, not solo, the
 * code differs, no mission to pick). why: static text. */
DsLaunchAction DsLaunchDecide(const DsLaunchInputs* in, const char** why);
/* "LAUNCH inputs: state 3 for 12 s, players 1, host 1, guard ok, transition 0, requested 1, destination 2, load 0,
 * menu 0, code ok, missions 81, record 0 keys 0x189/0x1 row 45, pick none" ("?" for -1). */
void DsLaunchInputsLine(const DsLaunchInputs* in, char* out, size_t size);

/* After the call: what the game did. */
typedef enum DsLaunchStage { DS_LS_CALLED, DS_LS_MARKED, DS_LS_PREPARING, DS_LS_MISSION, DS_LS_FAILED } DsLaunchStage;
/* Next stage from the stage now, the time since the call and what the game shows; *why on DS_LS_FAILED. */
DsLaunchStage DsLaunchFollow(DsLaunchStage now, float since_call, uint32_t state, int requested, const char** why);

#endif
