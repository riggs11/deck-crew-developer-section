/* ds_lobby_zone.h (Backend, 0.2.136 lobby-deck): the lobby's own bounds, apart from the platform's section size, and the
 * inside test as a pure function, so it can be tested offline. The lobby is the lobby deck (riggs/dev_section/floor/
 * lobby_deck: 11 x 9 tiles of 1.9926 m), laid from the platform centre into -x / -y: x -21.919..0, y -17.933..0. It
 * covers the pad section (x -19.926..0, y -15.94..0, cell (2, 3)) and one tile more on its -x and -y sides; the pads do
 * not move (ds_pads.c). */
#ifndef DS_LOBBY_ZONE_H
#define DS_LOBBY_ZONE_H

#define DS_LOBBY_TILE 1.9926f
#define DS_LOBBY_TILES_X 11
#define DS_LOBBY_TILES_Y 9
#define DS_LOBBY_X0 (-21.919f) /* = -11 tiles; the +x edge is 0 */
#define DS_LOBBY_Y0 (-17.933f) /* = -9 tiles; the +y edge is 0 */
/* the deck unit's centre, m from the platform centre */
#define DS_LOBBY_DECK_CX (DS_LOBBY_X0 * 0.5f) /* -10.9595 */
#define DS_LOBBY_DECK_CY (DS_LOBBY_Y0 * 0.5f) /* -8.9665 */

/* 1 when (x, y), m from the platform centre, is in the lobby grown by `margin` on every side (a negative margin shrinks
 * it: ZoneTick enters ZONE_SWITCH_MARGIN inside the edge and leaves ZONE_SWITCH_MARGIN outside). The z test is the
 * caller's. */
static inline int DsLobbyInside(float x, float y, float margin)
{
    return x > DS_LOBBY_X0 - margin && x < margin && y > DS_LOBBY_Y0 - margin && y < margin;
}

#endif
