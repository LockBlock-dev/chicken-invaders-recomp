/* Game.h - Chicken Invaders game-specific classes, entities, and state controllers. */
#ifndef GAME_H
#define GAME_H

#include "Uve.h"

class TForm1;
extern TForm1 *Form1;

struct Player;
class GameController;

/* ---- Application context & world/wave controllers ---------------------- */

struct AppCtx
{
  char pad0[0x98];
  void *f98;                            /* +0x98  log list owner */
  char pad9C[0x1E0 - 0x9C];
  void *dx;                             /* +0x1E0 */
  char pad1E4[0x1F4 - 0x1E4];
  void *bg;                             /* +0x1F4  background */
  void *spr1f8;                         /* +0x1F8 */
  void *spr1fc;                         /* +0x1FC */
  void *spr200;                         /* +0x200 */
  void *spr204;                         /* +0x204 */
  void *spr208;                         /* +0x208 */
  void *playerSprites;                  /* +0x20C */
  void *particleASpr;                   /* +0x210 */
  void *bulletSpr;                      /* +0x214 */
  void *particleBSpr;                   /* +0x218 */
  void *missileSpr;                     /* +0x21C */
  void *exhaustSpr;                     /* +0x220 */
  void *shieldSpr;                      /* +0x224 */
  void *eggSpr;                         /* +0x228 */
  void *feather;                        /* +0x22C */
  void *giftSpr;                        /* +0x230 */
  void *astSmallSpr;                    /* +0x234 */
  void *astBigSpr;                      /* +0x238 */
  void *astAltSmallSpr;                 /* +0x23C */
  void *astAltBigSpr;                  /* +0x240 */
  void *debrisSprites;                  /* +0x244 */
  void *f248;                           /* +0x248 */
  void *heartSpr;                       /* +0x24C */
  char pad250[0x258 - 0x250];
  void *logoSpr;                        /* +0x258 */
  void *bossSprites;                    /* +0x25C */
  UveSound *sound260;                   /* +0x260 */
  UveSound *snd612;                     /* +0x264 */
  void *snd268;                         /* +0x268 */
  UveSound *sound26c;                   /* +0x26C */
  void *snd624;                         /* +0x270 */
  void *sound274;                       /* +0x274 */
  void *snd632;                         /* +0x278 */
  void *snd636;                         /* +0x27C */
  UveSound *snd640;                     /* +0x280 */
  UveSound *snd644;                     /* +0x284 */
  UveSound *sound288;                   /* +0x288 */
  void *snd652;                         /* +0x28C */
  UveSound *snd656;                     /* +0x290 */
  void *snd3;                           /* +0x294 */
  GameController *world;                /* +0x298 */
  void *hud;                            /* +0x29C */
  int colorkey1;                        /* +0x2A0 */
  int colorkey2;                        /* +0x2A4 */
  union { void *surf680; void *fontSm; };   /* +0x2A8 */
  void *fontBig;                        /* +0x2AC */
  void *fontSmall;                      /* +0x2B0 */
  unsigned char quit;                   /* +0x2B4 */
};

#define g_ctx (*(AppCtx **)&Form1)

struct App
{
  void wipe();
  char pad0[0x1e0];
  UveDX *dx;                            /* +0x1E0 */
  void PlaySoundAt(class Sound *snd, int x);
};

class StateBase
{
public:
  StateBase(int a);
  virtual void tick() {}
  union { int f04; int seed; };         /* +0x20 */
  union { int f08; int f8; };           /* +0x24 */
  union { int f0c; int fC; };           /* +0x28 */
  int f10;                              /* +0x2C */
};

class GameController : public UveListOwner, public StateBase
{
public:
  GameController(void *dx);
  virtual ~GameController();
  virtual void Update();
  virtual void tick();
  Background *list;                     /* +0x30 */
  Player *players[2];                   /* +0x34 */
  union { int f3c; Player *player3; };  /* +0x3C */
  void *enemyList;                      /* +0x40 */
  void *bulletList;                     /* +0x44 */
  void *enemyBulletList;                /* +0x48 */
  void *missileList;                    /* +0x4C */
  void *debrisList;                     /* +0x50 */
  void *particleList;                   /* +0x54 */
  void *exhaustList;                    /* +0x58 */
  void *pickupList;                     /* +0x5C */
  void *f60;                            /* +0x60 */
  union { unsigned char cheat100; unsigned char cheatFlag; bool detail; };  /* +0x64 */
  bool cheat101;                        /* +0x65 */
  char pad66[2];
  AnsiString hs_name[5];                /* +0x68 */
  int hs_score[5];                      /* +0x7C */
  int f90;                              /* +0x90 */
  char pad94[4];
  int f98;                              /* +0x98 */
};

struct RandState8
{
  int f0, f04, f08, f0c;
  union { int f10; unsigned char flag72; };
  union { int f14; int waveTick; };
  union { int f18; int stageCol; };
  union { int f1c; int sysRow; };
  RandState8(int a, int b, int c, int d) { RandInit((int *)this, a, b, c, d); }
};

class WaveController : public UveListOwner, public StateBase
{
public:
  WaveController(void *dx);
  virtual void Update();
  virtual void tick();
  int scrollX;                          /* +0x30 */
  int scrollY;                          /* +0x34 */
  RandState8 rand;                      /* +0x38 */
  bool isEmpty() { return anchor.a == 0; }
  void AddEnt(void *i) { List_Append(&anchor, i); }
};

struct SysData
{
  char pad0[0x14];
  void *head;                           /* +0x14 */
  char pad18[0x30 - 0x18];
  int minX;                             /* +0x30 */
  int maxX;                             /* +0x34 */
  char pad38[0x40 - 0x38];
  int xBase;                            /* +0x40 */
  char pad44[0x48 - 0x44];
  unsigned char dropFlag;               /* +0x48 */
  char pad49[0x54 - 0x49];
  int waveNo;                           /* +0x54 */
};

struct FMgrB { char pad[0x38]; void *f38; };
struct HSC
{
  void save();
  char pad[0x0C];
  FMgrB *f0C;
  char pad2[0x68 - 0x10];
  char *names[5];                       /* +0x68 */
  int scores[5];                        /* +0x7C */
};

/* ---- HUD, text popups & high-score name entry -------------------------- */

struct HiscoreInput { char pad[68]; unsigned char keys[256]; unsigned char prev[256]; };
struct HiscoreLevel { char pad[0x34]; HiscoreInput *input; };

class HighScoreEditor : public UveBase
{
public:
  HighScoreEditor(void *dx, int idx, int score);
  virtual void Update();
  AnsiString name;                      /* +0x14 */
  int cursorX;                          /* +0x18 */
  int cursorY;                          /* +0x1C */
  int slot;                             /* +0x20 */
  int score;                            /* +0x24 */

  bool edge(const int *tbl)
  {
    int k = tbl[slot];
    HiscoreInput *in = ((HiscoreLevel *)owner)->input;
    return (in->keys[k] & 0x80) && !(in->prev[k] & 0x80);
  }
};

class Messenger : public UveBase
{
public:
  Messenger(void *dx);
  virtual void Update();
  inline void setMsg(AnsiString text, int delay, int duration, int blinkDiv)
  {
    s1 = text;
    f24 = delay;
    f1C = duration;
    blink1 = blinkDiv;
  }
  AnsiString s1;                        /* +0x14 */
  AnsiString s2;                        /* +0x18 */
  int f1C, f20, f24, f28, blink1, blink2;   /* +0x1C..+0x30 */
};

class DelayText : public UveBase
{
public:
  DelayText(void *dx, int y_, AnsiString text_, int a_, int b_)
    : UveBase(dx), text(text_), y(y_), count(a_), timer(b_) {}
  virtual void Update();
  AnsiString text;                      /* +0x14 */
  int y;                                /* +0x18 */
  int count;                            /* +0x1C */
  int timer;                            /* +0x20 */
};

/* ---- Small PODs & particle systems ------------------------------------- */

struct SV { void *v; };
struct Pair { union { int p0; int x; }; union { int p1; int y; }; };
struct Spark { double x, y, vx, vy; union { int life; int speed; }; };

class Explosion : public UveBase
{
public:
  Explosion(void *world, int x, int y, int count, int speedMax, int angleBase,
            int spread, unsigned char alpha);
  virtual void Update();
  union { unsigned char alpha; unsigned char grav; };   /* +0x14 */
  char pad[3];
  int count;                            /* +0x18 */
  Spark el[250];                        /* +0x1C */
};

class Smoke : public UveBase
{
public:
  Smoke(void *world, int x, int y, int count, int speedMax, int angleBase,
        int spread, unsigned char alpha);
  virtual void Update();
  union { unsigned char alpha; unsigned char grav; };   /* +0x14 */
  char pad[3];
  int count;                            /* +0x18 */
  Spark el[250];                        /* +0x1C */
};

/* ---- Player, projectiles, pickups & debris ----------------------------- */

class Player : public Sprite
{
public:
  Player(void *dx, int kind);
  virtual void Update();
  void draw();
  int filtX, filtY;                     /* +0x94, +0x98 */
  int velX, playerIdx, tiltFrame;       /* +0x9C, +0xA0, +0xA4 */
  RandState randState;                  /* +0xA8 */
  int invulnT, shieldT;                 /* +0xB8, +0xBC */
  int lives, weapon, missiles, hitCount, dispScore, score;   /* +0xC0..+0xD4 */
  bool kd(int *tbl);
  bool ke(int *tbl);
  bool kh(int k);
  unsigned char fireHeld;               /* +0xD8 */
  char pad217[3];
};

class IntroChicken : public Sprite
{
public:
  IntroChicken(void *dx);
  virtual void Update();
  union { int f94; int radius; };       /* +0x94 */
  union { int f98; int angle; };        /* +0x98 */
};

#pragma pack(push, 4)
class Feather : public Sprite
{
public:
  Feather(void *world, double a, double b);
  virtual void Update();
  double fx, fy;                        /* +0x94, +0x9C */
  double fA4, fAC;                      /* +0xA4, +0xAC */
  int fB4;                              /* +0xB4 */
  RandState state;                      /* +0xB8 */
};
#pragma pack(pop)

#pragma pack(push, 1)
class ChickenLeg : public Sprite
{
public:
  ChickenLeg(void *world, double a, double b);
  virtual void Update();
  double fx, fy;                        /* +0x94, +0x9C */
  double fA4, fAC;                      /* +0xA4, +0xAC */
  int fB4;                              /* +0xB4 */
  int fB8, fBC;                         /* +0xB8, +0xBC */
};
#pragma pack(pop)

class Bonus : public Sprite
{
public:
  Bonus(void *dx, int x, int y);
  virtual void Update();
  int f94;                              /* +0x94 */
};

class Egg : public Sprite
{
public:
  Egg(void *dx, int x, int y, int kind);
  virtual void Update();
  int timer;                            /* +0x94 */
  int kind;                             /* +0x98 */
};

class Bullet : public Sprite
{
public:
  Bullet(void *dx, int playerIdx, int x, int y, int angle);
  virtual void Update();
  void HitScan();
  union { double f94; double px; };     /* +0x94 */
  union { double f9c; double py; };     /* +0x9C */
  union { int fa4; int idx; };          /* +0xA4 */
  union { int fa8; int age; };          /* +0xA8 */
  union { int fac; int angle; };        /* +0xAC */

  bool onScreenX()
  {
    if (!chain)
      return false;
    int lx = c24 ? x : x - ((UveDX *)owner)->f54;
    lx -= ((Surf *)chain)->hotX;
    return (lx >= 0 && lx < ((UveDX *)owner)->width)
        || (lx + ((Surf *)chain)->w >= 0 && lx + ((Surf *)chain)->w < ((UveDX *)owner)->width);
  }
  bool onScreenY()
  {
    if (!chain)
      return false;
    int ly = c24 ? y : y - ((UveDX *)owner)->scroll;
    ly -= ((Surf *)chain)->hotY;
    return (ly >= 0 && ly < ((UveDX *)owner)->height)
        || (ly + ((Surf *)chain)->h >= 0 && ly + ((Surf *)chain)->h < ((UveDX *)owner)->height);
  }
};

class Missile : public Sprite
{
public:
  Missile(void *dx, int playerIdx, int x, int y);
  virtual void Update();
  union { double f94; double x; };      /* +0x94 */
  union { double f9c; double y; };      /* +0x9C */
  union { double fa4; double speed; };  /* +0xA4 */
  union { int fac; int fAC; };          /* +0xAC */
  union { int fb0; int heading; };      /* +0xB0 */
};

/* ---- Enemies & boss ---------------------------------------------------- */

class Enemy : public Sprite
{
public:
  Enemy(void *dx) : Sprite(dx, 0, 0, 0) { cooldown = 0; }
  Enemy(void *dx, int kind) : Sprite(dx, 0, 0, 0) { cooldown = kind; }
  virtual void TakeDamage(int attackerIdx, int damage) {}
  virtual int KillOnTouch(int slot) {}
  union { int hp; int f94; };           /* +0x94 */
  union { int cooldown; int f98; int timer; };   /* +0x98 */
};

class Asteroid : public Enemy
{
public:
  Asteroid(void *uve, double x, double y, int face, int type, int size, int minspeed, int maxspeed);
  virtual void Update();
  virtual void TakeDamage(int slot, int damage);
  virtual int KillOnTouch(int slot);
  bool onScreenX()
  {
    if (!chain) return false;
    int lx = c36 ? x : x - ((UveDX *)owner)->f54;
    lx -= ((Surface *)chain)->hotX;
    return (lx >= 0 && lx < ((UveDX *)owner)->width)
        || (lx + ((Surface *)chain)->w >= 0 && lx + ((Surface *)chain)->w < ((UveDX *)owner)->width);
  }
  bool onScreenY()
  {
    if (!chain) return false;
    int ly = c36 ? y : y - ((UveDX *)owner)->scroll;
    ly -= ((Surface *)chain)->hotY;
    return (ly >= 0 && ly < ((UveDX *)owner)->height)
        || (ly + ((Surface *)chain)->h >= 0 && ly + ((Surface *)chain)->h < ((UveDX *)owner)->height);
  }
  bool OnScreen() { return onScreenX() && onScreenY(); }
  union { double X; double posX; double fx; };    /* +0x9C */
  union { double Y; double posY; double fy; };    /* +0xA4 */
  union { double dx; double vx; };                /* +0xAC */
  union { double dy; double vy; };                /* +0xB4 */
  union { int face; int angle; };                 /* +0xBC */
  union { int speed; int fC0; };                  /* +0xC0 */
  union { int type; int kind; int fC4; };         /* +0xC4 */
  union { int size; int variant; };               /* +0xC8 */
};

class Chicken : public Enemy
{
public:
  Chicken(void *dx, int gx, int gy, char kind, int behav, int idx);
  virtual void Update();
  virtual void TakeDamage(int attackerIdx, int damage);
  virtual int KillOnTouch(int slot);
  int curX;                             /* +0x9C */
  int curY;                             /* +0xA0 */
  int homeX;                            /* +0xA4 */
  int homeY;                            /* +0xA8 */
  int hue1;                             /* +0xAC */
  int hue2;                             /* +0xB0 */
  int lifetime;                         /* +0xB4 */
  int mode;                             /* +0xB8 */
  int kind;                             /* +0xBC */
  RandState randState;                  /* +0xC0 */
};

class Boss : public Enemy
{
public:
  Boss(void *dx, int kind);
  virtual void Update();
  virtual void TakeDamage(int slot, int damage);
  virtual int KillOnTouch(int slot);
  union { double posX; double xd; };    /* +0x9C */
  union { double posY; double yd; };    /* +0xA4 */
  int trackSlot;                        /* +0xAC */
  int heading;                          /* +0xB0 */
  int waypointIdx;                      /* +0xB4 */
  RandState randState;                  /* +0xB8 */
};

class Planet : public Enemy
{
public:
  Planet(void *dx, int x, int speed);
  virtual void Update();
  int f9c;                              /* +0x9C */
  int fa0;                              /* +0xA0 */
};

#endif /* GAME_H */
