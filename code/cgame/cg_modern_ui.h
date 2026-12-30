// Shared by the modern scoreboard and the round bar

#pragma once

#include "cg_local.h"

// All positions are in a screen of 941 units high, and scaled at the end
#define SB_SCREEN_HEIGHT 941.0f
#define SB_WIDTH         1358.0f

#define SB_ART "textures/ovl/marcador/"

typedef struct {
    const char *name;
    float       unitsPerPixel; // size of the letters in the atlas
    float       height;
} sbFont_t;

typedef enum {
    SB_LEFT,
    SB_CENTER
} sbAlign_t;

extern float          sbScale;
extern const sbFont_t sbText;
extern const sbFont_t sbTitle;

// Sets the scale for this frame, narrow screens shrink everything by their width
void  SB_BeginDraw(void);
void  SB_Part(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t shader);
void  SB_Pic(const char *name, float x, float y, float w, float h, const vec4_t color);
void  SB_Icon(const char *name, float x, float y, float size, const vec4_t color);
void  SB_PlayerIcon(int team, qboolean dead, float x, float y, float size, const float *color);
// The picture of the account, or the helmet when there is none
void SB_PlayerFace(int client, int team, qboolean dead, float x, float y, float helmet, float picture, const float *color);
float SB_TextWidth(const sbFont_t *font, const char *text, float pixels);
void  SB_Text(
     const sbFont_t *font, const char *text, float x, float y, float pixels, sbAlign_t align, const vec4_t color
 );

void SB_TextFit(
    const sbFont_t *font, const char *text, float x, float y, float pixels, float maxWidth, const vec4_t color
);

// Results of the last "scores" command. team is 0 for who does not play
void RB_ScoresReceived(const int teamScore[2], const int team[MAX_CLIENTS], const qboolean dead[MAX_CLIENTS]);

// Players of a free for all, in the order of the server
void TB_ScoresReceived(const int *clients, const int *kills, int count);

// Kills at the top right
void KF_Add(int victim, int attacker, const char *text);
void KF_ResetStreak(int client);

// Scores that the bar at the top has. side is 0 for the Allies
int RB_TeamScore(int side); // -1 if it is not known yet
int TB_PlayerKills(int client); // of a free for all, with the deaths seen since then
int SB_PlayerKills(int client); // from the last "scores" command

void SB_Frame(const char *name, float x, float y, float w, float h, float corner, const vec4_t color);

// Last "scores" command
typedef struct {
    int      clientNum;
    int      team;
    qboolean dead;
    int      kills;
    int      total;
    char     time[16];
    char     ping[8];
} sbRow_t;

typedef struct {
    sbRow_t  rows[MAX_CLIENTS];
    int      numRows;
    int      teamScore[2];
    qboolean received;
} sbData_t;

const sbData_t *SB_Data(void);

// Everything that is known of a player, in the place of the card of the scoreboard
void SB_DrawProfile(const sbRow_t *row, float x, float y, float w, float h);
const char     *SB_MapName(void);

// What the kill feed saw of a player since this client came in
typedef struct {
    char        name[64];
    int         kills;
    int         deaths;
    int         heads;
    int         grenades;
    int         bestStreak;
    const char *weapons[12]; // icons
    int         weaponKills[12];
} kfStats_t;

const kfStats_t *KF_Stats(int client);

// Result of the match, in place of the scoreboard until the key of the scores is pressed
qboolean CG_EndScreenShown(void);
void     CG_DrawEndScreen(void);
