/* JK M5B61 BOTTOM: what the in-game bottom screen shows, read from the
 * game's own state once a frame (cgame side: JK_CgBtmInfo in
 * cg_main.cpp; drawn by jk_btm.cpp). Plain C layout, no engine types. */
#ifndef JK_BTMINFO_H
#define JK_BTMINFO_H

#define JKBI_MAXWEAP	32
#define JKBI_MAXFORCE	12

typedef struct {
	int valid;			/* 0 = no snapshot yet / not in play */
	int health, armor, maxHealth;
	int force, forceMax;
	int inCamera;			/* a scripted scene is running */
	int curWeapon;			/* weapon_t */
	unsigned weapons;		/* bit per weapon_t the player owns */
	int ammo[JKBI_MAXWEAP];		/* -1 = the weapon uses no ammo */
	const char *weaponIcon[JKBI_MAXWEAP];	/* the game's own icon path, or "" */
	unsigned forceOwned;		/* bit per showPowers[] slot the player has */
	int forceSel;			/* showPowers[] slot selected */
	const char *forceIcon[JKBI_MAXFORCE];	/* icon path per showPowers[] slot */
	int forceFP[JKBI_MAXFORCE];	/* forcePowers_t per slot */
} JkBtmInfo;

#ifdef __cplusplus
extern "C" {
#endif
int JK_CgBtmInfo(JkBtmInfo *out);	/* 1 when out->valid */
#ifdef __cplusplus
}
#endif

#endif
