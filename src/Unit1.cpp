#pragma option push -b-
#include <vcl.h>
#pragma hdrstop

#include <windows.h>
#include <ddraw.h>
#include <mmreg.h>
#include <dsound.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Game.h"
#include "Unit1.h"

/* Shipped Unit1 _BSS layout:
 *   0x45B1D0: Form1 (4 B; also aliased as g_ctx)
 *   0x45B1D4: g_sin[256] (0x800 B)
 *   0x45B9D4: g_cos[256] (0x800 B)
 */
TForm1 *Form1;
extern "C" { double g_sin[256]; double g_cos[256]; }

/* Shipped Unit1 _DATA head (0x44D2DC..0x44D404): keys + bossTrackX/Y */

/* ==== gamedata.cpp ==== */


extern "C"
{
  int g_keyUpA[2] = {17, 72};
  int g_keyDownA[2] = {45, 80};
  int g_keyMoveLeftA[2] = {30, 75};
  int g_keyMoveRightA[2] = {32, 77};
  int g_keyUpB[2] = {17, 200};
  int g_keyDownB[2] = {45, 208};
  int g_keyMoveLeftB[2] = {30, 203};
  int g_keyMoveRightB[2] = {32, 205};
  int g_keyFireA[2] = {42, 54};
  int g_keyFireB[2] = {42, 57};
  int g_keyMissileA[2] = {29, 157};
  int g_keyMissileB[2] = {31, 28};
}

int g_bossTrackX[5][5] = {{320,540,100,440,200},{320,540,100,320,320},{320,540,320,100,320},{320,100,100,540,540},{100,200,320,440,540}};
int g_bossTrackY[5][5] = {{200,200,200,200,200},{200,200,200,200,400},{100,250,400,250,100},{200,100,400,100,400},{100,400,100,400,100}};

/* Single inline random helper (uses Borland _lrand via rand32 macro) */
static inline int ci_random(int n) { return n ? rand32() % n : 0; }

extern "C" inline void HudBanner_Set(Messenger *hud, AnsiString text, int a, int b, int c)
{
  hud->s2 = text;
  hud->f28 = a;
  hud->f20 = b;
  hud->blink2 = c;
}

struct Form   /* the shipped @Form@ class (dllexport: exports @@Form@drawProgress) */
{
  void drawProgress(int x, int y, int fill, int w, int h);   /* 0x40A990, progressbar.cpp */
  char pad0[0x1e0];
  DXx *dx;                     // +0x1E0
  void *f1e4;                  // +0x1E4  font list
  void *f1e8;                  // +0x1E8  gfx list
  void *f1ec;                  // +0x1EC  sound list
  void *f1f0;
  void *f1f4, *f1f8, *f1fc, *f200, *f204, *f208, *f20c, *f210, *f214, *f218;
  void *f21c, *f220, *f224, *f228, *f22c, *f230, *f234, *f238, *f23c, *f240;
  void *f244, *f248, *f24c, *f250, *f254, *f258, *f25c, *f260, *f264, *f268;
  void *f26c, *f270, *f274, *f278, *f27c, *f280, *f284, *f288, *f28c, *f290;
  void *f294, *f298, *f29c;
  void *f2a0, *f2a4;
  void *f2a8, *f2ac, *f2b0;
  void AddGfx(void *i) { List_Append((char *)f1e8 + 0x14, i); }
  void AddSfx(void *i) { List_Append((char *)f1ec + 0x14, i); }
  void AddFont(void *i) { List_Append((char *)f1e4 + 0x14, i); }
};   /* R65: moved verbatim from assets_loadall.cpp:55 (decl only; ProgressBar_Draw ships first) */

/* --- 0x40151C..0x401737: math / state / rand utils --- */

/* ==== angle256.cpp ==== */
/* 0x40151C Angle256(dx,dy) — direction to 0..255 angle.
 * Recovered shape (matches byte-for-byte after the ternary polarity and the
 * float/long-double multiply order were corrected):
 *   - the zero check truncates dx to int and takes the integer abs
 *   - the ternary is written false-first: dy < 0 ? 0 : 128
 *   - the scale multiplies constant-first: 256.0f * a * <long double>
 */

extern "C" int Angle256(double dx, double dy)
{
  if (abs((int)dx) < 0.05)
    return dy < 0.0 ? 0 : 128;
  double a = atan(-dy / dx);
  if (dx < 0.0f) a += 3.141;
  a = 1.5705 - a;
  int v = (int)(256.0f * a / 6.282);
  if (v < 0) v += 0x100;
  if (v > 255) v -= 0x100;
  return v;
}

/* ==== randstate_ctor.cpp ==== */
/* RandState::RandState(int) @0x4015FC - 65 B, 23 instructions - EQUAL(code).
 *
 * (The IDA name for this address is RandState_Init.)
 *
 *   class RandStateX                  // vtable 0x4506xx, four int fields
 *   {
 *   public:
 *     StateBase(int s);              // seed = s; f8 = 0; fC = seed; f10 = 0;
 *     virtual void tick();            // polymorphic ...
 *     int seed, f8, fC, f10;          // ... but NO virtual destructor
 *   };
 *
 * The whole body turned on one declaration.  With a virtual destructor the
 * class is a "throw during construction" case, so BCC32 opens an EH try level
 * in the constructor and emits
 *
 *     call <__CPPexceptionInit>
 *     mov  WORD PTR [ebp-0x14],8      <-- the extra instruction, 5 edit ops
 *
 * The original has no state write at all, i.e. the real class is polymorphic
 * (the ctor does store a vptr) but its destructor is not virtual.  Switching
 * the probe class to `virtual void tick();` and no declared destructor removes
 * the state write and makes the body instruction-identical.
 *
 * Measured path: 5 edit ops (member dllexport + virtual dtor) -> 4 (a named
 * `RandStateX *self = this;` promotes `this` into ebx but adds a `mov eax,ebx`
 * copy and rewrites the stores through eax) -> EXACT once the virtual dtor is
 * gone and the members are written plain (`seed = s; f8 = 0; fC = seed;
 * f10 = 0;`).
 *
 * Also falsified, so nobody retries it: the callee-saved promotion this body
 * showed was NOT an -O flag difference.  -O2, -O2 -Og, -Ox, -O2 -Oe and
 * "-O2 -Og -Oe -Om -Op -Oi -Ol" all give the identical 5 edit ops (-O3 is
 * rejected by BCC32), because -O2 already implies the sub-options.
 */

StateBase::StateBase(int s)
{
  seed = s;
  f8 = 0;
  fC = seed;
  f10 = 0;
}

/* StateBase::tick() is inline in worlddecl.h -> emits at 0x40EBE4 */

/* ==== game.cpp ==== */
/* game.cpp - the state-machine helpers + Player_CountActive + Sound_IsPlaying,
 * one recovered translation unit (they shared the original file).
 *
 * Shared views: randstate.hpp's RandState (mn/mx/cur/dir = the old TRandState
 * Min/Max/Cur/Dir), worlddecl.h's GameController (players[2] at +0x34 = the old
 * GameState), uvedecl.h's UveSound/SoundOwner (via ctxdecl.h), apidecl.h for the
 * extern "C" prototypes.  TEntityState is the vmt+f04/tick/next/fuse head that
 * director_update.cpp and wavecontroller.hpp also walk. */

#ifndef GAME_TENTITYSTATE
#define GAME_TENTITYSTATE
struct TEntityState { void **vmt; int f04, tick, next, fuse; };
typedef void (__cdecl *TEntityUpdate)(TEntityState *);
#endif

extern "C" void State_Tick(void *S_)
{
#define S ((TEntityState *)S_)
  S->tick++;
  if (S->fuse > 0)
  {
    S->fuse--;
    if (S->fuse == 0)
    {
      S->f04 = S->next;
      S->tick = 0;
      ((TEntityUpdate)S->vmt[0])(S);
    }
  }
#undef S
}

/* Sound_IsPlaying lives in sound_isplaying_exact.cpp (0x4161E0) - the copy that used to live here lost the COMDAT race */

/* ==== game_stateset.cpp ==== */

#ifndef GAME_TENTITYSTATE
#define GAME_TENTITYSTATE
struct TEntityState { void **vmt; int f04, tick, next, fuse; };
typedef void (__cdecl *TEntityUpdate)(TEntityState *);
#endif

extern "C" void State_Set(void *S_, int AState, int ADelay)
{
#define S ((TEntityState *)S_)
  if (S->next != AState)
  {
    S->next = AState;
    S->fuse = ADelay;
  }
#undef S
}


/* ==== randinit.cpp ==== */
/* 0x401688 RandInit - 110 B, 50 instructions.  EQUAL(code) + EQUAL(norm).
 *
 *   void RandInit(RandState *st, int mn, int mx, int cur, int dir)
 *   {
 *     st->mn = mn;
 *     st->mx = mx;
 *     if (cur == -1)
 *     {
 *       int span = (*(RandStateAliasP **)&st)->mx - st->mn;   // note the aliasing read
 *       st->cur = (span ? rand32() % span : 0) + st->mn;
 *     }
 *     else if (cur == 0) st->cur = st->mn;
 *     else st->cur = cur;
 *     if (dir == 0) st->dir = (rand32() % 2) * 2 - 1;
 *     else st->dir = dir;
 *   }
 *
 * Three separate details, each measured (playbook 43):
 *
 * 1. the accumulator must be ONE statement - `st->cur = (d ? rand32() % d : 0) + st->mn;`.
 *    Written as `st->cur = d ? ... : 0; st->cur += st->mn;` the compiler stores 0 and then
 *    does a read-modify-write on memory (one instruction more, and a different shape);
 * 2. the `cur` chain tests **zero first** (`else if (cur == 0)`), which puts `st->cur = st->mn`
 *    on the fall-through path exactly as the binary does;
 * 3. the store-to-load forwarding of `mx` has to be defeated.  The binary stores with `ecx`
 *    and then RE-reads `mov edi,DWORD PTR [ebx+4]`; a plain `st->mx` read lets the compiler
 *    forward the register (`mov edi,edx`, one byte shorter, which shifts every later branch
 *    target).  Reading through an aliasing pointer-to-pointer - `(*(RandStateAliasP **)&st)->mx` -
 *    keeps `ebx` as the base (no extra `mov eax,ebx`) while forcing the reload.  `int *`,
 *    `RandState &a = *st`, `RandState *a = st;` and an inline `(RandState2 *)st` cast were all
 *    tried: the reference/pointer forms add `mov eax,ebx`, the casts still forward.
 */

struct RandStateP { int mn, mx, cur, dir; };   /* renamed: randstate_ctor.cpp owns the polymorphic RandStateX */
/* Layout-identical twin: the aliasing read below must go through a *different* type, or the
 * optimizer sees through the cast and forwards the stored register again. */
struct RandStateAliasP { int mn, mx, cur, dir; };

extern "C" void RandInit(int *st_, int mn, int mx, int cur, int dir);   /* apidecl.h/randstate.hpp signature */

extern "C" void RandInit(int *st_, int mn, int mx, int cur, int dir)
{
#define st ((RandStateP *)st_)
  st->mn = mn;
  st->mx = mx;
  if (cur == -1)
  {
    int span = (*(RandStateAliasP **)&st)->mx - st->mn;
    st->cur = (span ? rand32() % span : 0) + st->mn;
  }
  else if (cur == 0) st->cur = st->mn;
  else st->cur = cur;
  if (dir == 0) st->dir = (rand32() % 2) * 2 - 1;
  else st->dir = dir;
}

#undef st

/* ==== game_pingpong.cpp ==== */

extern "C" void PingPong(int *v)
{
#define R ((RandState *)v)
  if (R->cur <= R->mn) R->dir = 1;
  if (R->cur >= R->mx) R->dir = -1;
  R->cur += R->dir;
  if (R->mn > R->cur) R->cur = R->mn;
  if (R->mx < R->cur) R->cur = R->mx;
#undef R
}


/* --- 0x401738: DelayText::Update --- */

/* ==== textpopup.cpp ==== */
/* 0x401738 TextPopup_Update = DelayText::Update - instruction-exact.
 *
 * Countdown popup: while count > 0 just tick it down; otherwise draw the text
 * centered at (320, y) on the world's back buffer and tick the kill timer.
 *
 * Class model: the shared delaytext.hpp DelayText.  The old local view spelled
 * +0x14 `x` (really the AnsiString text, passed to DrawText_Centered), +0x1C
 * spritePtr (= count) and +0x20 unk32 (= timer); world = the UveBase owner,
 * its dst is read at +0x28; dead = UveBase::disposed.
 */


#define WORLD_DST (*(void **)((char *)owner + 0x28))

void DelayText::Update()
{
  if (count > 0)
  {
    --count;
  }
  else
  {
    DrawText_Centered(g_ctx->fontSm, WORLD_DST, 320, y, text, 6);   /* shipped reads g_ctx+0x2A8 */
    --timer;
    if (timer <= 0) disposed = 1;
  }
}

#undef WORLD_DST

/* --- 0x401788..0x403293: Entities A + Boss ctor --- */

/* ==== starclass.cpp ==== */
/* rand32(): apidecl.h (long) */

IntroChicken::IntroChicken(void *dx) : Sprite(dx, 0, 0, 0)
{
  f98 = rand32() % 256;
  f94 = rand32() % 5000 + 2000;
}


/* ==== spiral.cpp ==== */
/* the row is the member IntroChicken::Update() (@IntroChicken@Update$qv) - VMT 0x4507E4 slot +4,
 * stored by IntroChicken's ctor.  The vptr stays at +0 where `void *vmt` was. */
/* g_ctx: declared in ctxdecl.h */
extern "C" void * __fastcall Sprite_Get(void *set, int idx);
void IntroChicken::Update()
{
#define self ((IntroChicken *)this)
  int frame = 20 - self->radius / 50;
  if (frame < 15) frame = 15;
  if (frame > 20) frame = 20;
  ++self->angle;
  if (self->angle < 0) self->angle += 256;
  if (self->angle > 255) self->angle -= 256;
  self->radius -= self->radius / 50 + 1;
  self->x = (int)(self->radius * g_cos[self->angle] + 320.0);
  self->y = (int)(self->radius * g_sin[self->angle] + 240.0);
  self->spritePtr = Sprite_Get(g_ctx->particleBSpr, frame);
  self->Sprite::Update();
  if (self->radius < 20) self->dead = 1;
}

#undef self

/* ==== background_scroller.cpp ==== */
/* 0x401918 BackgroundScroller_Update = Background::update - 251 B, instruction-exact.
 *
 * Background tick: chase warpX toward warpY, apply shake, wrap the scroll
 * position into 0..479 and double-blit the background with a RECT built from
 * the surface size.
 *
 * Class model: the shared viewdecl.h Background (: UveBase; warpX +0x14,
 * warpY +0x18, scrollPos +0x1C, shake +0x20) and Surface (w/h +0x18/+0x1C).
 * The owner is the world: dst is read at +0x28 and the shake mirror written
 * at +0x58 (raw offsets - worlddecl.h spells those slots f0c/exhaustList).
 *
 * Shape notes: the background pointer must be an inline expression (the binary
 * reloads g_ctx + 0x1F4 for the second blit), the RECT is a 4-int array built
 * in the order top/bottom/left/right, and the scroll position is read into a
 * local so the final "return pos" reuses the tested value instead of reloading
 * it after the second blit.
 */

void Background::Update()
{
  if (warpX < warpY) warpX++;
  if (warpX > warpY) warpX--;
  scrollPos += warpX + shake;
  if (shake > 0) shake = -shake + 1;
  else if (shake < 0) shake = -shake - 1;
  if (shake) ((UveDX *)owner)->scroll = -shake;
  if (scrollPos < 0) scrollPos += 480;
  if (scrollPos > 479) scrollPos -= 480;
  int rc[4];
  rc[1] = scrollPos;
  rc[3] = ((Surface *)g_ctx->bg)->h;
  rc[0] = 0;
  rc[2] = ((Surface *)g_ctx->bg)->w;
  SpriteBlt(g_ctx->bg, ((UveDX *)owner)->surf28, 0, 0, rc, 0, 1.0);
  int pos = scrollPos;
  if (pos > 0)
  {
    rc[1] = 0;
    rc[3] = pos;
    SpriteBlt(g_ctx->bg, ((UveDX *)owner)->surf28, 0, ((Surface *)g_ctx->bg)->h - pos, rc, 0, 1.0);
  }
  return;
}

/* ==== featherburst.cpp ==== */
/* FeatherBurst_ctor @0x401A14 - 291 B - EQUAL(code), instruction-exact.
 *
 *   class ChickenLeg : public Sprite        // vtable 0x4507D0, sizeof 0xC0
 *   {
 *     ChickenLeg(void *world, double a, double b) : Sprite(world, 0, 0, 0)
 *     {
 *       int angle = rand32() % 0x100;        // and 0x800000FF adjust idiom
 *       int speed = rand32() % 10;           // idiv 10
 *       *(Pair *)(this + 0x94) = *(Pair *)&a;    // +0x94 / +0x98
 *       *(Pair *)(this + 0x9C) = *(Pair *)&b;    // +0x9C / +0xA0
 *       fA4  = (double)speed * g_cos[angle];     // fild/fmul g_cos[ebx*8]
 *       fAC  = (double)speed * g_sin[angle];
 *       fB4  = rand32() % 0x100;
 *       fB8  = rand32() % 0x40 - 0x20;
 *       fBC  = 0;
 *       chain = Sprite_Get(g_ctx->feather, 0);   // g_ctx + 0x22C
 *     }
 *   }
 *
 * Class model: the shared debris.hpp ChickenLeg.  The two 8-byte copies stay
 * raw offset writes (they make BCC32 reuse the cached `this` for a pair of
 * stores - see NEAR_MISS.md); Sprite_Get stays Delphi-`register` (apidecl.h).
 */


ChickenLeg::ChickenLeg(void *world, double a, double b) : Sprite(world, 0, 0, 0)
{
  int angle = rand32() % 0x100;
  int speed = rand32() % 10;
  *((Pair *)((char *)this + 0x94)) = *((Pair *)&a);
  *((Pair *)((char *)this + 0x9C)) = *((Pair *)&b);
  fA4 = (double)speed * g_cos[angle];
  fAC = (double)speed * g_sin[angle];
  fB4 = rand32() % 0x100;
  fB8 = rand32() % 0x40 - 0x20;
  fBC = 0;
  chain = Sprite_Get(g_ctx->feather, 0);
}


/* ==== egg_falling.cpp ==== */
/* 0x401B54 EggFalling_Update = ChickenLeg::Update - 359 B, instruction-exact.
 *
 * Falling egg physics: timer countdown (kill on expiry), gravity, a bounce at
 * y > 460 that either zeroes the velocity (|v| < 1.0) and re-arms the respawn
 * timer, or reflects it through -|v| * 0.5, a 256-entry angle wrap, then
 * position, sprite frame (angle / 8) and Sprite_step.
 *
 * The call at the |v| test really targets 0x444A70 (`_fabs`), not sin(): an
 * earlier version used sin() and still compared EQUAL(code) because the
 * comparison masks call targets - a wrong callee is invisible to it.
 *
 * The velocity reset is a CHAINED assignment `this->fAC = this->fA4 = 0.0;` -- that
 * is what makes BCC load the constant once and emit fst/fstp instead of
 * folding it to integer zero stores.  The order matters: fAC is the inner
 * assignment, so it is stored first.
 *
 * Class model: the shared debris.hpp ChickenLeg (fx/fy doubles at +0x94/+0x9C,
 * dead = the inherited UveBase::disposed at +0x10).
 */

/* fabs/__ftol come from the RTL headers (C++ linkage), as in particlea_ctor.cpp */

void ChickenLeg::Update()
{
  if (this->fBC > 0)
  {
    this->fBC--;
    if (this->fBC == 0) this->disposed = 1;
  }
  this->fx += this->fA4;
  this->fy += this->fAC;
  if (this->fy > 460.0)
  {
    if (fabs(this->fAC) < 1.0)
    {
      this->fA4 = this->fAC = 0.0;
      this->fB8 = 0;
      if (this->fBC == 0) this->fBC = rand32() % 50 + 10;
    }
    else
    {
      this->fAC = -fabs(this->fAC * 0.5);
    }
  }
  else
  {
    this->fAC = 0.5 + this->fAC;
  }
  this->fB4 += this->fB8;
  if (this->fB4 < 0) this->fB4 += 256;
  if (this->fB4 > 255) this->fB4 -= 256;
  this->x = (int)this->fx;
  this->y = (int)this->fy;
  this->chain = Sprite_Get(g_ctx->feather, this->fB4 / 8);
  Sprite::Update();
}


/* ==== driftdebris_ctor.cpp ==== */
/* 0x401CD0 DriftDebris ctor row = Feather::Feather(world, dblX, dblY).
 * 215 B, instruction-exact.  Class model: the shared debris.hpp Feather
 * (Sprite chain + RandState state at +0xB8, sizeof 0xC8); the ctor's first
 * Pair write lands on +0x94, spelled f98 in the shared header (was "hp" in
 * the old local view - same offset, the Sprite base ends at 0x94).
 * The Update body is Feather::Update in gift.cpp; the dtor is emitted here.
 */

Feather::Feather(void *world, double a, double b) : Sprite(world, 0, 0, 0), state(0, 15, -1, 0)
{
  *(Pair *)&fx = *(Pair *)&a;
  *(Pair *)&fy = *(Pair *)&b;   /* shipped Pair write lands at +0x9C */
  chain = Sprite_Get(g_ctx->debrisSprites, 0);
  fB4 = rand32() % 50 + 50;
  fA4 = (double)(rand32() % 20 - 10);
  fAC = (double)(rand32() % 20 - 10);
}

/* ==== gift.cpp ==== */
/* 0x401DE8 GiftDrift_Update = Feather::Update - instruction-exact.
 *
 * Drifting feather: PingPong on the rand state (+0xB8), velocity damping
 * toward 0 by 0.5 steps (+0xA4/+0xAC), position += velocity (+0x94/+0x9C,
 * gravity +2.0 on y), x/y int mirrors (+0x14/+0x18), sprite frame from the
 * angle (+0xC0 = state.cur) / 2, Sprite_step, then the kill timer at +0xB4
 * (sets disposed +0x10 on expiry) and the step result returned in eax.
 *
 * Class model: the shared debris.hpp Feather.  The body keeps the raw
 * `char *` view via the selfBytes macro: a real pointer local costs one extra
 * instruction (BCC32 copies instead of promoting `this` to ebx).
 */

void Feather::Update()
{
#define selfBytes ((char *)this)
  PingPong((int *)(selfBytes + 184));
  if (*(double *)(selfBytes + 164) > 0) *(double *)(selfBytes + 164) -= 0.5;
  if (*(double *)(selfBytes + 164) < 0) *(double *)(selfBytes + 164) += 0.5;
  if (*(double *)(selfBytes + 172) > 0) *(double *)(selfBytes + 172) -= 0.5;
  if (*(double *)(selfBytes + 172) < 0) *(double *)(selfBytes + 172) += 0.5;
  *(double *)(selfBytes + 148) += *(double *)(selfBytes + 164);
  *(double *)(selfBytes + 156) += *(double *)(selfBytes + 172) + 2.0;
  *(int *)(selfBytes + 20) = (int)*(double *)(selfBytes + 148);
  *(int *)(selfBytes + 24) = (int)*(double *)(selfBytes + 156);
  *(void **)(selfBytes + 28) = Sprite_Get(g_ctx->debrisSprites, *(int *)(selfBytes + 192) / 2);
  ((Sprite *)this)->Sprite::Update();
  --*(int *)(selfBytes + 180);
  if (*(int *)(selfBytes + 180) <= 0) *(unsigned char *)(selfBytes + 16) = 1;
}

#undef selfBytes

/* ==== giftclass.cpp ==== */
/* rand32(): apidecl.h (long) */


Bonus::Bonus(void *dx, int x_, int y_) : Sprite(dx, x_, y_, 0)
{
  chain = Sprite_Get(g_ctx->giftSpr, rand32() % 32);
  f94 = rand32() % 5 + 2;
}
/* FLATCLASS experiment: out-of-line Bonus::~Bonus() {} removed - implicit dtor only. */

/* ==== falling.cpp ==== */

/* R10: the row (395 B @0x415024) is reached by the qualified member call
 * Sprite::Update() below (sprite_step.cpp owns the definition). */

/* the row is the member Bonus::Update() (@Bonus@Update$qv) - VMT 0x4507A8 slot +4,
 * stored by Bonus's ctor.  f94 (+0x94) is the fall speed; disposed is the +0x10 flag. */
void Bonus::Update()
{
#define self ((Bonus *)this)
  self->y += self->f94;
  if (self->y > 500) self->disposed = 1;
  Sprite::Update();
}

#undef self

/* ==== asteroid.cpp ==== */
/* rand32(): apidecl.h (long) */
/* Sprite_step(): prototype in apidecl.h */

/* uses ci_random */








/* the real Explosion/Smoke members live in particlea_ctor.cpp / particleb_ctor.cpp;
 * empty duplicates here won the COMDAT race and produced 1-slot vtables
 * (same defect as Bonus, UNIT_LAYOUT Update 118/119). */

/* no member definitions here: giftclass.cpp owns them.  Empty stubs used to win the
 * duplicate-symbol race and their dtor-only class emitted a vtable whose second slot was
 * the Smoke type descriptor (UNIT_LAYOUT Update 118/119). */






Asteroid::Asteroid(void *_uve, double _x, double _y, int _face, int _type, int _size, int _minspeed, int _maxspeed)
  : Enemy(_uve, 0)
{
  X = _x;
  Y = _y;
  speed = _minspeed + ci_random(_maxspeed);
  face = _face;
  dx = g_cos[face] * speed;
  dy = g_sin[face] * speed;
  type = _type;
  size = _size;
  if (type == 2)
  {
    if (size == 0) chain = Sprite_Get(g_ctx->astSmallSpr, rand32() % 32);
    else chain = Sprite_Get(g_ctx->astBigSpr, rand32() % 32);
  }
  else
  {
    if (size == 0) chain = Sprite_Get(g_ctx->astAltSmallSpr, rand32() % 32);
    else chain = Sprite_Get(g_ctx->astAltBigSpr, rand32() % 32);
  }
  hp = (((WaveController *)g_ctx->world->enemyList)->rand.sysRow + (size == 0)) ? 10 : 5;
}
/* Asteroid::takeDamage is owned by diver_takedamage.cpp (the shipped row is 467 B; the
 * copy that used to live here compiled to 135 instructions instead of 156 and made the
 * COMDAT winner flip between links - see DUPLICATE_DEFS.md).  Declared, not defined. */

/* onScreenX/Y are inline in asteroid.hpp now */

/* Asteroid::update() used to live here under the lowercase spelling - dead code: the
 * shipped row (@Asteroid@Update$qv, 766 B) is the member defined in diver_update.cpp,
 * and this duplicate made the table point at the wrong symbol. */


/* ==== diver_update.cpp ==== */



/* UveBase::owner is a void* in the shared view; this TU walks it as its own `Owner`
 * view, so the cast lives in one macro instead of a second UveBase declaration. */
#define own ((UveDX *)owner)



/* Explosion: one declaration, in particles.hpp */


void Asteroid::Update()
{
  int trail = angle + 0x80;
  if (angle < 0) angle += 0x100;
  if (angle > 0xFF) angle -= 0x100;

  fx += vx;
  fy += vy;

  if (fy > 500.0f
      || (fy < -40.0f && vy < 0.0f)
      || (fx < -40.0f && vx < 0.0f)
      || (fx > 680.0f && vx > 0.0f))
    disposed = 1;

  if (g_ctx->world->cheatFlag)
  {
    if (OnScreen())
    {
      int pitch = fC0 / 4 * 0x100;
      if (pitch < 0) pitch = 0;
      if (pitch > 0x4FF) pitch = 0x4FF;
      if (fC4 == 3)
      {
        List_Append((char *)g_ctx->world->exhaustList + 0x14,
                    new Explosion(owner, x, y, 10, pitch, trail, 0x80, 1));
      }
      else
      {
        List_Append((char *)g_ctx->world->exhaustList + 0x14,
                    new Smoke(owner, x, y, 10, pitch, trail, 0x80, 1));
      }
    }
  }

  x = (int)fx;
  y = (int)fy;
  Sprite::Update();
}

/* Explosion/Smoke members are owned by particlea_ctor.cpp / particleb_ctor.cpp; the
 * empty duplicates that used to live here won the COMDAT race (UNIT_LAYOUT 118/119). */

#undef own

/* ==== diver_takedamage.cpp ==== */
/* 0x402538 Diver_TakeDamage = Asteroid::takeDamage - instruction-exact.
 *
 * On lethal damage: impact sound (g_ctx+0x284), an Explosion particle on the
 * particle list, a 1/30 GiftBox (Bonus) drop on the pickup list guarded by the
 * SysData drop flag (+0x48), 100*(vx+vy)+300 score to the attacker slot, then
 * the dead flag.
 *
 * Class model: the shared asteroid.hpp Asteroid (Enemy base gives hp +0x94;
 * x/y/owner/disposed come from the Sprite/UveBase chain), sysdata.hpp,
 * particles.hpp Explosion, bonus_def.hpp Bonus, worlddecl/ctxdecl views.
 */


void Asteroid::TakeDamage(int slot, int damage)   /* R118: was takeDamage */
{
  if (hp <= 0) return;
  hp -= damage;
  if (hp <= 0)
  {
    ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->snd644), x);
    List_Append((char *)g_ctx->world->particleList + 0x14,
                new Explosion(owner, x, y, 50,
                              (variant == 0 ? 5 : 3) << 8, 0, 256, 1));
    if (!((SysData *)g_ctx->world->enemyList)->dropFlag && !(rand32() % 30))
    {
      Bonus *gift = new Bonus(owner, x, y);
      List_Append((char *)g_ctx->world->pickupList + 0x14, gift);
      ((SysData *)g_ctx->world->enemyList)->dropFlag = 1;
    }
    if (g_ctx->world->players[slot])
    {
      int add = 100 * (int)(vx + vy) + 300;
      g_ctx->world->players[slot]->score += add;
    }
    disposed = 1;
  }
}

/* ==== asteroid_killontouch.cpp ==== */

struct Player;
extern "C" void Player_TakeHit(Player *p);

/* Asteroid's class is asteroid.hpp; this unit only owns the KillOnTouch slot body
 * (Player_KillOnTouch @0x40270C), kept as a free function. */

/* Player_KillOnTouch @0x40270C, 30 B: slot +0xC of the Asteroid table.
 * The shipped dispatch site (PlayerCollide_Enemies @0x404EBF) pushes the
 * entity then the slot and pops 8, so `this` is unused and the slot is the
 * argument - a member, exactly like the rest of the object. */
int Asteroid::KillOnTouch(int slot)
{
  Player_TakeHit((Player *)((AppCtx *)g_ctx)->world->players[slot]);
}


/* ==== chicken_ctor.cpp ==== */




Chicken::Chicken(void *dx, int gx, int gy, char kind_, int behav, int idx)
  : Enemy(dx, idx), randState(0, 9, -1, 0)
{
  x = 10 * gx - 2880;
  y = -gy * 4;
  curX = homeX = gx;
  curY = homeY = gy;
  kind = kind_;
  if (kind_ == 3)
    RandInit((int *)&randState, 0, 7, -1, 0);
  mode = behav;
  chain = Sprite_Get(g_ctx->spr1f8, 0);
  hp = 1 + ((WaveController *)g_ctx->world->enemyList)->rand.sysRow;
  hue1 = rand32() % 256;
  hue2 = rand32() % 256;
  lifetime = rand32() % 200 + 100;
  if (mode == 5) {
    x = curX;
    y = curY;
    lifetime = 5 + ((WaveController *)g_ctx->world->enemyList)->rand.sysRow;
    hue1 = 112;
  }
  if (mode == 6) {
    x = curX;
    y = curY;
    lifetime = 5 + ((WaveController *)g_ctx->world->enemyList)->rand.sysRow;
    hue1 = 144;
  }
}

/* ==== chicken_update.cpp ==== */
/* Chicken_Update @0x402958 - 1378 B (0x562), 337 instructions - EQUAL(code).
 *
 * UveListOwner slot-1 tick of Chicken (ex-BonusCarrier_Update), VMT 0x450754.
 * Reconstructed from the disassembly; the four levers that closed it are at the
 * bottom of this comment.
 *
 *   void Chicken_Update(Chicken *c)
 *   {
 *     int spriteAngle = 0;
 *     if (c->cooldown > 0) { c->cooldown--; return; }
 *     c->homeX = c->x; c->homeY = c->y;
 *     if (c->mode == 1) {                             // formation / hover
 *       enemyList->minX = *smaller(&enemyList->minX, &c->curX);
 *       enemyList->maxX = *larger (&enemyList->maxX, &c->curX);
 *       c->x = (c->x + c->curX + enemyList->xBase) / 2;
 *       c->y = (c->y + c->curY) / 2;
 *       spriteAngle = 0x80;
 *     }
 *     if (c->mode == 2) { hue1/hue2 ++ and wrap; curX = cos*300+320;
 *                         curY = sin*160+200; lerp; spriteAngle = Angle256(dp); }
 *     if (c->mode == 3) { hue1 ++ wrap;      curX = cos*300+320; curY++;
 *                         lerp; spriteAngle = hue1+0x40; }
 *     if (c->mode == 4) { hue1 ++ wrap;      curX = life*cos+320;
 *                         curY = life*sin*0.5+200; lerp; spriteAngle = hue1+0x40; }
 *     if (c->mode == 5 || c->mode == 6) { curX += life*cos; curY += life*sin;
 *                         lerp; spriteAngle = hue1; }
 *     if (c->y > 500) c->disposed = 1;
 *     PingPong((int *)&c->randState);
 *     switch (c->kind) { 0/1/2: chain = Sprite_Get(g_ctx->spr1f8/1fc/200, anim.cur);
 *                        3: dir=(spriteAngle+4)/8 wrapped to 0..31,
 *                           chain = Sprite_Get(g_ctx->spr208, dir*8+anim.cur); }
 *     Sprite_step(c);
 *     if (rand32() % 500 == 0) {
 *       Egg *newEgg = new Egg(c->owner, c->x, c->y,
 *                                     random(enemyList->waveNo + 5) + 2);
 *       List_Append((char *)g_ctx->world->enemyBulletList + 0x14, newEgg);
 *       ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->sound274), c->x);
 *     }
 *   }
 *
 * The mode blocks are SIX INDEPENDENT `if`s, not a switch: each test re-reads
 * the member (`cmp DWORD PTR [ebx+0xb8],0x1/0x2/0x3/0x4`) and only 5|6 is folded
 * into one compare pair (`mov eax,[b8]; cmp eax,5; je; cmp eax,6; jne`), i.e.
 * `mode == 5 || mode == 6` sharing one body and one `spriteAngle = hue1`.
 * The `kind` test IS a switch: the value is loaded once and decremented
 * (`sub edx,1 / jb / je / dec / je / dec / je / jmp`), and its default arm is
 * empty.  `switch` -> that tree, `if` chain -> the [mem] compares: keep it that way.
 *
 * LEVERS
 *  1. The two bound updates are a POINTER-RETURNING inline helper used *inside*
 *     the assignment:
 *         enemyList->minX = *smaller(&enemyList->minX, &c->curX);
 *     `static inline int *smaller(int *a, int *b) { return *a < *b ? a : b; }`
 *     (and `larger` with `>`).  This is the only spelling that gives BCC32's
 *     2-instruction lvalue select
 *         mov esi,[edx] / cmp esi,[eax] / jl +2 / mov edx,eax
 *     (it holds the "then" address in the destination and patches in the "else"
 *     address with the conditional mov) -- the same shape class as Sprite_hit.
 *     DEAD ENDS, both measured: the `int &` ternary
 *     (`int &m = a < b ? a : b;` -> a full if/else with two g_ctx re-derivations,
 *     +2/block) and naming the result
 *     (`int *boundMin; boundMin = smaller(..); x = *boundMin;` -> one extra
 *     `mov reg,reg` copy per site, because the pointer gets a live range of its
 *     own; inlining the call in the assignment keeps the select result in the
 *     register the `*` then loads straight from).
 *  2. Every list access is spelled `((SysData *)g_ctx->world->enemyList)-><field>` in full at
 *     every site (playbook 86a): the binary re-derives the whole
 *     `ds:g_ctx -> +0x298 -> +0x40` chain per reference instead of caching it.
 *  3. The losange->target lerp `(a + b) / 2` is a real signed division: BCC emits
 *     `sar reg,1 / jns +1 / adc reg,0` (not a shift).  Write `/ 2`.
 *  4. The radius/angle trig must keep the C expression order
 *     `(int)((double)lifetime * g_cos[hue1] * 0.5f + 200.0f)`; the `(double)`
 *     conversion of *lifetime* (not of the product) is what puts `fild [b4]`
 *     first, and mode 2's asymmetric constants (cos*300+320 vs sin*160+200) are
 *     the 0x402EBC..0x402ECC float pool right after the body.
 *
 * Frame: 0x30 = { -0x04 newEgg, -0x18 EH state, -0x28 EH scratch,
 *                 -0x2C/-0x30 fild spills for Angle256 }; esi holds spriteAngle
 * (initialised to 0 and reused as the compare scratch in mode 1), ebx is `this`.
 * 2 EH-block data states (0x14 ctor guard, 0x08 append guard) + the reset to 0
 * come from `new` alone -- no explicit try/catch in the source.
 */








/* random(): asteroid.cpp (earlier in unit_entity) */

/* lvalue selects (see lever 1) */
static inline int *smaller(int *a, int *b) { return *a < *b ? a : b; }
static inline int *larger (int *a, int *b) { return *a > *b ? a : b; }

void Chicken::Update()
{
  Chicken *c = this;
  int spriteAngle = 0;

  if (c->cooldown > 0)
  {
    c->cooldown--;
    return;
  }
  c->homeX = c->x;
  c->homeY = c->y;

  if (c->mode == 1)
  {
    ((SysData *)g_ctx->world->enemyList)->minX =
      *smaller(&((SysData *)g_ctx->world->enemyList)->minX, &c->curX);
    ((SysData *)g_ctx->world->enemyList)->maxX =
      *larger(&((SysData *)g_ctx->world->enemyList)->maxX, &c->curX);
    c->x = (c->x + c->curX + ((SysData *)g_ctx->world->enemyList)->xBase) / 2;
    c->y = (c->y + c->curY) / 2;
    spriteAngle = 0x80;
  }
  if (c->mode == 2)
  {
    c->hue1++;
    if (c->hue1 < 0) c->hue1 += 0x100;
    if (c->hue1 > 0xFF) c->hue1 -= 0x100;
    c->hue2++;
    if (c->hue2 < 0) c->hue2 += 0x100;
    if (c->hue2 > 0xFF) c->hue2 -= 0x100;
    c->curX = (int)(g_cos[c->hue1] * 300.0f + 320.0f);
    c->curY = (int)(g_sin[c->hue2] * 160.0f + 200.0f);
    c->x = (c->x + c->curX) / 2;
    c->y = (c->y + c->curY) / 2;
    spriteAngle = Angle256((double)(c->curX - c->homeX),
                           (double)(c->curY - c->homeY));
  }
  if (c->mode == 3)
  {
    c->hue1++;
    if (c->hue1 < 0) c->hue1 += 0x100;
    if (c->hue1 > 0xFF) c->hue1 -= 0x100;
    c->curX = (int)(g_cos[c->hue1] * 300.0f + 320.0f);
    c->curY++;
    c->x = (c->x + c->curX) / 2;
    c->y = (c->y + c->curY) / 2;
    spriteAngle = c->hue1 + 0x40;
  }
  if (c->mode == 4)
  {
    c->hue1++;
    if (c->hue1 < 0) c->hue1 += 0x100;
    if (c->hue1 > 0xFF) c->hue1 -= 0x100;
    c->curX = (int)((double)c->lifetime * g_cos[c->hue1] + 320.0f);
    c->curY = (int)((double)c->lifetime * g_sin[c->hue1] * 0.5f + 200.0f);
    c->x = (c->x + c->curX) / 2;
    c->y = (c->y + c->curY) / 2;
    spriteAngle = c->hue1 + 0x40;
  }
  if (c->mode == 5 || c->mode == 6)
  {
    c->curX = (int)((double)c->lifetime * g_cos[c->hue1] + c->curX);
    c->curY = (int)((double)c->lifetime * g_sin[c->hue1] + c->curY);
    c->x = (c->x + c->curX) / 2;
    c->y = (c->y + c->curY) / 2;
    spriteAngle = c->hue1;
  }

  if (c->y > 500) c->disposed = 1;

  PingPong((int *)&c->randState);

  switch (c->kind)
  {
    case 0:
      c->chain = Sprite_Get(g_ctx->spr1f8, c->randState.cur);
      break;
    case 1:
      c->chain = Sprite_Get(g_ctx->spr1fc, c->randState.cur);
      break;
    case 2:
      c->chain = Sprite_Get(g_ctx->spr200, c->randState.cur);
      break;
    case 3:
    {
      int spriteFrame = (spriteAngle + 4) / 8;
      if (spriteFrame < 0) spriteFrame += 0x20;
      if (spriteFrame > 0x1F) spriteFrame -= 0x20;
      c->chain = Sprite_Get(g_ctx->spr208, spriteFrame * 8 + c->randState.cur);
      break;
    }
  }

  c->Sprite::Update();

  if (rand32() % 500 == 0)
  {
    Egg *newEgg;
    newEgg = new Egg(c->owner, c->x, c->y,
                         random(((SysData *)g_ctx->world->enemyList)->waveNo + 5) + 2);
    List_Append((char *)g_ctx->world->enemyBulletList + 0x14, newEgg);
    ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->sound274), c->x);
  }
}

/* ==== chicken_takedamage.cpp ==== */






/* g_ctx: declared in ctxdecl.h */
/* Sound_PlayAt(): prototype in apidecl.h */
/* Feather_ctor(): removed - the class ctors own these */
/* ParticleB_ctor(): removed - the class ctors own these */
/* GiftBox_ctor(): removed - the class ctors own these */

extern "C" unsigned operator_new(unsigned size);
/* rand32(): apidecl.h (long) */

void Chicken::TakeDamage(int attackerIdx, int damage)
{
  if (this->hp <= 0) return;
  if (this->cooldown > 0) return;
  this->hp -= damage;
  this->y -= 5;
  if (this->hp <= 0)
  {
    Smoke *particle;
    int inc;
    ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->snd632), this->x);

    ChickenLeg *feather = new ChickenLeg(this->owner, (double)this->x, (double)this->y);
    List_Append((char *)g_ctx->world->missileList + 0x14, feather);

    particle = new Smoke(this->owner, this->x, this->y, 50, 512, 0, 256, 1);
    List_Append((char *)g_ctx->world->particleList + 0x14, particle);

    if (g_ctx->world->players[attackerIdx])
    {
      inc = 100 * ((SysData *)g_ctx->world->enemyList)->waveNo + 1000;
      g_ctx->world->players[attackerIdx]->score += inc;
    }
    this->disposed = 1;

    if (((SysData *)g_ctx->world->enemyList)->dropFlag == 0 && rand32() % 50 == 0)
    {
      Bonus *gift;
      gift = new Bonus(this->owner, this->x, this->y);
      List_Append((char *)g_ctx->world->pickupList + 0x14, gift);
      ((SysData *)g_ctx->world->enemyList)->dropFlag = 1;
    }
  }
}

/* ==== chicken_kill.cpp ==== */

/* The shipped row at 0x403124 (48 B) is this virtual: `pd.cpp` documents that the original was
 * a member and that only an assignment-expression object operand reproduces BCC32's destructive
 * vtable load.  Body moved here so the vtable slot points at the real implementation. */
struct ObjDmg { virtual void A(); virtual void B(); virtual void TakeDamage(int slot, int dmg); };
struct WPlayers { char pad[52]; void *players[2]; };
struct ACtx { char pad[664]; WPlayers *world; };
struct Player;
extern "C" void Player_TakeHit(Player *p);
int Chicken::KillOnTouch(int slot)   /* R118: was Kill */
{
  ((ObjDmg *)this)->TakeDamage(slot, 100);
  Player_TakeHit((Player *)((ACtx *)g_ctx)->world->players[slot]);
}


/* ==== boss_ctor.cpp ==== */
/* RandInit(): prototype in randstate.hpp */
/* rand32(): apidecl.h (long) */




/* WorldPlayers + Player_TakeHit decl moved with KillOnTouch2 to boss_killontouch2.cpp (R12). */


/* FLATCLASS pass 62: no user-declared dtor. VMT 0x450738 slots measured in boss.hpp. */
Boss::Boss(void *dx, int kind) : Enemy(dx), randState(0, 9, -1, 0)
{
  waypointIdx = 0;
  trackSlot = kind;
  posX = (double)(rand32() % 640);
  posY = -100.0;
  heading = 128;
  x = (int)posX;
  y = (int)posY;
  chain = Sprite_Get(g_ctx->bossSprites, 0);
  hp = 10 * ((SysData *)((GameController *)g_ctx->world)->enemyList)->waveNo + 40;
}
/* Player_KillOnTouch2 body split to boss_killontouch2.cpp (R12 gen_boss_r12.py). */


/* --- 0x403294..0x4039CB: Boss methods --- */

/* ==== bosschicken_update.cpp ==== */
/* BossChicken_Update @0x403294 - 655 B (0x28F), 179 instructions - EQUAL(code).
 *
 *   void BossChicken_Update(Boss *b)
 *   {
 *     double dx = b->xd - (double)g_bossTrackX[b->trackSlot][b->waypointIdx];
 *     double dy = b->yd - (double)g_bossTrackY[b->trackSlot][b->waypointIdx];
 *     int target = Angle256(-dx, -dy);
 *     if (b->heading - target >  0x80) target += 0x100;
 *     if (b->heading - target < -0x80) target -= 0x100;
 *     b->heading = (int)(b->heading * 0.9 + target * 0.1);
 *     if (b->heading < 0)    b->heading += 0x100;
 *     if (b->heading > 0xFF) b->heading -= 0x100;
 *     b->xd += g_cos[b->heading] * 5.0f;
 *     b->yd += g_sin[b->heading] * 5.0f;
 *     if (fabs(dx) + fabs(dy) < 25.0f)
 *     {
 *       b->waypointIdx++;
 *       if (b->waypointIdx > 4) b->waypointIdx = 0;
 *     }
 *     PingPong(&b->anim);
 *     b->chain = Sprite_Get(g_ctx->bossSprites, b->frame);
 *     b->xd = (int)b->xd;
 *     b->yd = (int)b->yd;
 *     Sprite_step(b);
 *     Egg *egg = 0;                                  // <- declared OUTSIDE the if
 *     if (rand32() % 10 == 0)
 *     {
 *       egg = new Egg(b->world,
 *                     b->xd + rand32() % 100 - 50,
 *                     b->yd + rand32() % 50,
 *                     ci_random(((SysData *)g_ctx->world->enemyList)->waveNo + 5) + 2);
 *       List_Append((char *)g_ctx->world->enemyBulletList + 0x14, egg);
 *       ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->sound274), b->x);
 *     }
 *   }
 *
 * Five shape decisions, each measured.  Start: 149/179 (83%), 13 edit ops.
 *
 * 1. `g_bossTrackX` is a **2-D `int[][5]`**, not a flat array indexed by
 *    `5*slot+wp`.  The binary computes `lea eax,[eax+eax*4]` (the x5 row scale)
 *    once and then *two* `lea reg,[eax*4+X]` row pointers, indexing each with
 *    `[row+idx*4]`.  Written flat (`g_bossTrackX[base+idx]` with `base = 5*slot`)
 *    BCC folds the sum into the scaled index (`lea ecx,[edx+eax]; fild
 *    [ecx*4+X]`) - one instruction shorter, and wrong.  13 -> 8 edits.
 *
 * 2. The waypoint advance is two statements, not `++b->waypointIdx > 4`.  The
 *    compound form materialises the incremented value in a register
 *    (`mov edx,[b+0xB4]; cmp edx,4`); the original compares the *memory
 *    operand* directly (`cmp DWORD PTR [ebx+0xB4],0x4`), which only happens when
 *    the increment is its own statement and the test re-reads the member.
 *
 * 3. The egg `kind` argument is `ci_random(...)`, i.e. the *guarded* modulo
 *    `n ? rand32() % n : 0` (the same `static inline` helper already recovered
 *    in asteroid.cpp / randinit.cpp).  A plain `rand32() % n` puts the
 *    `call rand32` FIRST and divides by a scratch register with no guard; the
 *    ternary forces the divisor into a callee-saved register *before* the call
 *    and emits `test esi,esi / je` around the `idiv`.  8 -> 5 edits.
 *
 * 4. `g_ctx->world` etc. must stay inline in the expression.  A `GameController *w =
 *    g_ctx->world;` local loads `[g_ctx+0x298]` once, before `push 0x9c`, where
 *    the original reloads it inside each argument.
 *
 * 5. The `Egg *egg` temp is declared **before** the `if`, and assigned inside
 *    it.  That is the last instruction: it makes BCC close the EH try level at
 *    the end of the function, emitting the `mov WORD PTR [ebp-0x18],0x0` after
 *    `call Sound_PlayAt`.  With the declaration inside the `if` block the reset
 *    is dropped (level 0x14 -> 0x8 is emitted, 0 is not) - 178/179 forever.
 */

/* g_ctx: declared in ctxdecl.h */


/* uses ci_random */   /* unit_ui: own copy (no asteroid.cpp here) */

extern int g_bossTrackX[][5];    /* 0x44D33C - rows of 5 waypoints */
extern int g_bossTrackY[][5];    /* 0x44D3A0 */


void Boss::Update()
{
  Boss *b = this;
  double dx = b->xd - (double)g_bossTrackX[b->trackSlot][b->waypointIdx];
  double dy = b->yd - (double)g_bossTrackY[b->trackSlot][b->waypointIdx];

  int target = Angle256(-dx, -dy);
  if (b->heading - target > 0x80) target += 0x100;
  if (b->heading - target < -0x80) target -= 0x100;
  b->heading = (int)(b->heading * 0.9 + target * 0.1);
  if (b->heading < 0) b->heading += 0x100;
  if (b->heading > 0xFF) b->heading -= 0x100;

  b->xd += g_cos[b->heading] * 5.0f;
  b->yd += g_sin[b->heading] * 5.0f;

  if (fabs(dx) + fabs(dy) < 25.0f)
  {
    b->waypointIdx++;
    if (b->waypointIdx > 4) b->waypointIdx = 0;
  }

  PingPong(&b->randState.mn);   /* R12: old standalone `anim` == RandState.mn (+0xB8) */
  b->chain = Sprite_Get(g_ctx->bossSprites, b->randState.cur);   /* old `frame` == RandState.cur (+0xC0) */
  b->x = (int)b->xd;    /* +0x14 int mirror of the double +0x9C */
  b->y = (int)b->yd;
  ((Sprite *)b)->Sprite::Update();

  Egg *egg = 0;
  if (rand32() % 10 == 0)
  {
    egg = new Egg(b->owner,   /* R12: old standalone `world` == UveBase.owner (+0x0C) */
                  b->x + rand32() % 100 - 50,
                  b->y + rand32() % 50,
                  ci_random(((SysData *)g_ctx->world->enemyList)->waveNo + 5) + 2);
    List_Append((char *)g_ctx->world->enemyBulletList + 0x14, egg);
    ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->sound274), b->x);
  }
}

/* ==== boss_takedamage.cpp ==== */
/* uvesound.hpp is not needed: ctxdecl.h -> uvedecl.h declares UveSound */






/* g_ctx: declared in ctxdecl.h */
/* Sound_PlayAt(): prototype in apidecl.h */
/* rand32(): prototype in apidecl.h */
/* List_Append(): prototype in apidecl.h */

void Boss::TakeDamage(int slot, int damage)
{
  if (this->hp <= 0) return;
  if (this->cooldown > 0) return;
  this->hp -= damage;
  this->y -= 5;
  ((App *)g_ctx)->PlaySoundAt((Sound *)g_ctx->snd636, this->x);
  if (g_ctx->world->players[slot])
    g_ctx->world->players[slot]->score += 250;

  if (g_ctx->world->cheatFlag)
  {
    for (int i = 0; i < 2; i++)
    {
      Feather *d = new Feather(this->owner, (double)this->x, (double)this->y);
      List_Append((char *)g_ctx->world->debrisList + 0x14, d);
    }
  }

  if (this->hp <= 0)
  {
    Bonus *g;
    int add;
    Explosion *pa;
    g_ctx->sound288->play();

    g_ctx->world->list->shake = 20;

    for (int j = 0; j < 20; j++)
    {
      ChickenLeg *f = new ChickenLeg(this->owner, (double)(this->x + rand32() % 100 - 50),
                               (double)(this->y + rand32() % 100 - 50));
      List_Append((char *)g_ctx->world->missileList + 0x14, f);
    }

    for (int b = 0; b < 10; b++)
    {
      Smoke *pb = new Smoke(this->owner, this->x + rand32() % 100 - 50,
                                    this->y + rand32() % 100 - 50, 50, 1024, 0, 256, 1);
      List_Append((char *)g_ctx->world->particleList + 0x14, pb);
    }

    pa = new Explosion(this->owner, this->x, this->y, 200, 1280, 0, 256, 1);
    List_Append((char *)g_ctx->world->particleList + 0x14, pa);

    if (g_ctx->world->players[slot])
    {
      add = 1000 * ((SysData *)g_ctx->world->enemyList)->waveNo + 10000;
      g_ctx->world->players[slot]->score += add;
    }
    this->dead = 1;

    if (((SysData *)g_ctx->world->enemyList)->dropFlag == 0 && rand32() % 5 == 0)
    {
      g = new Bonus(this->owner, this->x, this->y);
      List_Append((char *)g_ctx->world->pickupList + 0x14, g);
      ((SysData *)g_ctx->world->enemyList)->dropFlag = 1;
    }

    if (g_ctx->world->cheatFlag)
    {
      for (int k = 0; k < 20; k++)
      {
        Feather *d2 = new Feather(this->owner, (double)this->x, (double)this->y);
        List_Append((char *)g_ctx->world->debrisList + 0x14, d2);
      }
    }
  }
}

/* ==== boss_killontouch2.cpp ==== */
struct Player;
extern "C" void Player_TakeHit(Player *p);

int Boss::KillOnTouch(int slot)
{
  Player_TakeHit(g_ctx->world->players[slot]);
}

/* --- 0x4039CC..0x4042CF: Entities B --- */

/* ==== diveclass.cpp ==== */

   /* players @+0x34 */
      /* world   @+0x298 */
struct Player;
extern "C" void Player_TakeHit(Player *p);



/* Measured with the shipped bytes (not guessed): this ctor at 0x4039CC installs
 * VMT 0x45071C, whose slot [4] is the 99-byte body at 0x403A84 (row
 * `DivingEnemy_Update`, a member of THIS class - see diving.cpp).  The sibling
 * table 0x450770 belongs to a different class (`Asteroid`, ctor 0x401FE4, rows
 * Diver_Update / Diver_TakeDamage / Player_KillOnTouch), so the two are not
 * duplicates and must not share a class name. */

Planet::Planet(void *dx, int x_, int speed) : Enemy(dx)
{
  x = x_;
  y = -100;
  f9c = x_;
  fa0 = speed;
  chain = g_ctx->f248;
}

/* ==== diving.cpp ==== */

/* 0x403A84 is slot [4] of VMT 0x45071C (class Planet, ctor 0x4039CC), so
 * the row is the class's own member function.  Vptr implicit at +0, so pad0
 * covers +04..+0F: dead +0x10, x +0x14, y +0x18 unchanged. */
void Planet::Update()
{
  y = (int)(y * 0.9 + *(int *)((char *)this + 0xA0) * 0.1);
  Sprite::Update();
  int result = ((List *)((char *)((UveListOwner *)g_ctx->world->enemyList) + 20))->count();
  if (--result == 0) *(int *)((char *)this + 0xA0) = 600;
  if (y > 580) dead = 1;
}

/* ==== pbclass.cpp ==== */




Bullet::Bullet(void *dx, int playerIdx, int x_, int y_, int angle) : Sprite(dx, 0, 0, 0)
{
  int slot = (angle + 4) / 8;
  if (slot < 0) slot += 32;
  if (slot > 31) slot -= 32;
  fa4 = playerIdx;
  f94 = (double)x_;
  f9c = (double)y_;
  fac = angle;
  fa8 = 0;
  chain = Sprite_Get(g_ctx->bulletSpr, slot);
}

/* ==== bullet_update.cpp ==== */

/* 0x403BD0 is slot [4] of the vtable the Bullet ctor installs (0x450708), i.e. the
 * `update()` LNode declares pure - so the row is Bullet::Update(), not a free
 * function taking `self`.  The method is non-virtual in this view, so `vptr`
 * stays an explicit member and every field offset is unchanged. */

void Bullet::Update()
{
  age++;
  px += (double)age * g_cos[angle];
  py += (double)age * g_sin[angle];
  x = (int)px;
  y = (int)py;
  Sprite::Update();
  HitScan();
  if (!(onScreenX() && onScreenY()))
    disposed = 1;
}

/* ==== bullet_hitscan.cpp ==== */
/* 0x403CF4 Bullet_HitScan - 270 B, 88 instructions (asm-normalized tier, near miss).
 *
 *   void Bullet_HitScan(Bullet *bullet)
 *   {
 *     ListIterBH it;
 *     it.start((Entity **)&((SysData *)g_ctx->world->enemyList)->head);   // anchor = head; cur = *anchor
 *     while (!it.done())
 *     {
 *       Entity *ent = it.item();
 *       it.step();
 *       if (!ent->f98 && Sprite_hit(ent, this))
 *       {
 *         ((void (__cdecl *)(Entity *, int, int))ent->vptr[2])(ent, bullet->idx, 1);
 *         List_Append((char *)g_ctx->world->particleList + 0x14,
 *                     new Explosion(bullet->owner, bullet->x, bullet->y,
 *                                   10, 0x200, 0, 0x100, 1));
 *         bullet->disposed = 1;
 *         return;
 *       }
 *     }
 *   }
 *
 * The one instruction that was missing is the try-level close to 0
 * (`mov WORD PTR [ebp-0x18],0x0`) on the loop-continue path, and it appears as
 * soon as the loop body *declares* something: `Explosion *p;` at the top of the
 * body (assigned inside the `if`) makes the loop body the EH region, so its close
 * lands at the back edge.  Declaring `p` inside the `if` instead leaves the region
 * at 0x8 and the store never appears - which is why the row sat at 2 edits and why
 * re-checking it in the real build (playbook 41) showed the same residue:
 * the EH *count* was wrong, not the module (playbook 48).
 * `it.start` re-reads the member it just assigned (playbook 28a) and the body is
 * `void` (28b) - both already in this source.
 */

struct Entity;


struct Entity
{
  void **vptr;                 /* +0x00 */
  char pad0[4];
  Entity *next;                /* +0x08 */
  char pad1[0x98 - 0xC];
  int f98;                     /* +0x98 */
};


/* g_ctx from ctxdecl.h */
/* Sprite_hit(): apidecl.h */


struct ListIterBH
{
  Entity **anchor;
  Entity *cur;
  void start(Entity **head) { anchor = head; cur = *anchor; }
  int done() { return cur == 0; }
  Entity *item() { return cur; }
  void step() { cur = cur->next; }
};

void Bullet::HitScan()
{
  ListIterBH it;
  it.start((Entity **)&((SysData *)g_ctx->world->enemyList)->head);
  while (!it.done())
  {
    Explosion *p;                            /* loop-body declaration opens the EH region */
    Entity *ent = it.item();
    it.step();
    if (!ent->f98 && Sprite_hit(ent, this))
    {
      ((void (__cdecl *)(Entity *, int, int))ent->vptr[2])(ent, idx, 1);
      p = new Explosion((void *)owner, x, y, 10, 0x200, 0, 0x100, 1);
      List_Append((char *)g_ctx->world->particleList + 0x14, p);
      disposed = 1;
      return;
    }
  }
}

/* ==== misclass.cpp ==== */




Missile::Missile(void *dx, int playerIdx, int x_, int y_) : Sprite(dx, 0, 0, 0)
{
  fac = playerIdx;
  f94 = (double)x_;
  f9c = (double)y_;
  fa4 = 0.0;
  fb0 = Angle256(320.0 - f94, 200.0 - f9c);
  chain = Sprite_Get(g_ctx->missileSpr, 0);
}

/* ==== homingmissile_update.cpp ==== */


struct EnemyEnt
{
  void *vmt;
  char pad4[4];
  void *next;              /* +0x08 */
  virtual void slot0();
  virtual void slot1();
  virtual void TakeDamage(int attackerIdx, int damage);   /* slot 2 */
};
#define MISSILE_SPRITES (*(void **)((char *)g_ctx + 0x21C))   /* ctxdecl spells +0x21C shieldSpr */
/* HomingMissile_Update @0x403EF8 - 702 B (0x2BE), 203 instructions - EQUAL(code).
 *
 *   void HomingMissile_Update(Missile *m)
 *   {
 *     int trail = m->heading + 0x80;                    // wrapped to [0,255]
 *     if (trail < 0) trail += 0x100;
 *     if (trail > 0xFF) trail -= 0x100;
 *     m->speed += 0.25f;                                // +0xA4
 *     m->f94 += g_cos[m->heading] * m->speed;             // +0x94
 *     m->f9c += g_sin[m->heading] * m->speed;             // +0x9C
 *     int frame = (m->heading + 4) / 8;                 // signed /8, then mod 32
 *     if (frame < 0) frame += 0x20;
 *     if (frame > 0x1F) frame -= 0x20;
 *     m->chain = Sprite_Get(g_ctx->missileSpr, frame);   // g_ctx + 0x21C
 *     t = new Smoke(m->owner,
 *                       (int)(g_cos[trail] * 14.0f + m->f94),
 *                       (int)(g_sin[trail] * 14.0f + m->f9c),
 *                       15, 0x200, trail, 0x80, 1);
 *     List_Append((char *)g_ctx->world->exhaustList + 0x14, t);   // world + 0x58
 *     x = (int)f94;
 *     m->f9c = (int)m->f9c;
 *     Sprite_step(m);
 *     if (m->f9c < 200.0f)
 *     {
 *       for (iter over g_ctx->world->enemyList; *iter; )        // world + 0x40
 *         e->TakeDamage(m->fAC, 50);                            // vtable slot 2
 *       g_ctx->world->list->shake = 15;                         // world + 0x30 -> +0x20
 *       g_ctx->sound288->play();                                // g_ctx + 0x288
 *       boom = new Explosion(m->owner, m->Sprite::x, m->Sprite::y, 200, 0x500, 0, 0x100, 1);
 *       List_Append((char *)g_ctx->world->particleList + 0x14, boom);   // world + 0x54
 *       m->disposed = 1;
 *     }
 *   }
 *
 * 202/203 on the first build.  The single missing instruction was the last EH
 * state write (`mov WORD PTR [ebp-0x1C],0x8` after `m->disposed = 1`), and it is
 * lever 9c again: BOTH particle pointers have to be declared at the top of the
 * function (`Smoke *t = 0; Explosion *boom = 0;`) and assigned at their
 * `new`.  Hoisting only the Explosion one leaves a single replaced instruction
 * instead of the missing write; hoisting the Explosion one inside the `if` block
 * is the same 1-edit miss.  That is now three bodies where the *declaration
 * scope* of a `new` temporary decides an EH state write.
 *
 * Second find, and the first time compare_code and compare_norm disagreed on a
 * row that is otherwise byte-identical: the enemy loop calls `eax+0x8`, not
 * `eax+0x4`.  compare_code masks any `call <TARGET>` - including
 * `call DWORD PTR [eax+off]` - so the vtable SLOT INDEX is invisible to it,
 * while compare_norm compares the raw bytes and caught it.  The class needs the
 * AGENTS entity ABI: slot0 = destructor, slot1 = Update, slot2 = TakeDamage -
 * i.e. two virtuals must be declared before `TakeDamage`, even though neither is
 * ever called here.  Always run compare_norm on a row before promoting it.
 *
 * Everything else matched first time: the trail particle is evaluated
 * right-to-left (1, 0x80, trail, 0x200, 15, then the y expression, then x,
 * owner, this), the y coordinate before x; `g_ctx->world` is reloaded per use
 * rather than cached; and the sound is the `UveSound::play()` inline already
 * proved in player_collide_pickups.cpp - the same three guarded __stdcall COM
 * virtuals, but with `v12(0, 0, 0)` (the HiscoreState_Update variant passes
 * 0,0,1 - the two play overloads differ only in that argument).
 */
/* HomingMissile_Update @0x403EF8 - 702 B (0x2BE), 203 instructions. First body. */


/* Explosion: one declaration, in particles.hpp */



void Missile::Update()
{
  Missile *m = this;
  Explosion *boom = 0;
  Smoke *t = 0;
  int trail = m->heading + 0x80;
  if (trail < 0) trail += 0x100;
  if (trail > 0xFF) trail -= 0x100;

  m->speed += 0.25f;
  m->f94 += g_cos[m->heading] * m->speed;
  m->f9c += g_sin[m->heading] * m->speed;

  int frame = (m->heading + 4) / 8;
  if (frame < 0) frame += 0x20;
  if (frame > 0x1F) frame -= 0x20;
  m->chain = Sprite_Get(g_ctx->missileSpr, frame);

  t = new Smoke(m->owner,
                               (int)(g_cos[trail] * 14.0f + m->f94),
                               (int)(g_sin[trail] * 14.0f + m->f9c),
                               15, 0x200, trail, 0x80, 1);
  List_Append((char *)g_ctx->world->exhaustList + 0x14, t);

  m->Sprite::x = (int)m->f94;    /* +0x14 int mirror of the double f94 +0x94 (union x hides it) */
  m->Sprite::y = (int)m->f9c;
  m->Sprite::Update();

  if (m->f9c < 200.0f)
  {
    ListIter it((char *)g_ctx->world->enemyList + 0x14);
    while (it)
    {
      EnemyEnt *e = (EnemyEnt *)*it;
      ++it;
      e->TakeDamage(m->fAC, 0x32);
    }
    g_ctx->world->list->shake = 15;
    g_ctx->sound288->play();
    boom = new Explosion(m->owner, m->Sprite::x, m->Sprite::y, 200, 0x500, 0, 0x100, 1);
    List_Append((char *)g_ctx->world->particleList + 0x14, boom);
    m->disposed = 1;
  }
}

#undef MISSILE_SPRITES

/* ==== eggclass.cpp ==== */



Egg::Egg(void *dx, int x_, int y_, int kind_) : Sprite(dx, 0, 0, 0)
{
  x = x_;
  y = y_;
  kind = kind_;   /* +0x98 */
  timer = 0;
  chain = Sprite_Get(g_ctx->eggSpr, 0);
}
/* FLATCLASS experiment: out-of-line Egg::~Egg() {} removed - dtor inline-empty in egg.hpp. */

/* ==== egg.cpp ==== */
/* 0x404250 EggDrop_Update = Egg::Update - instruction-exact.
 *
 * Egg drop: step the sprite, then either fall (timer==0: y += kind, bounce
 * frame at y > 450 with the impact sound at g_ctx+0x270 and frame 1 of
 * g_ctx+0x228, re-arm timer=1) or count the fuse up to 50 and kill.
 *
 * Class model: the shared egg.hpp Egg (timer +0x94, kind +0x98; dead is the
 * inherited UveBase::disposed +0x10, spritePtr is Sprite's chain union +0x1C).
 * The local Sound_PlayAt stub is gone - apidecl.h declares the real row.
 */

void Egg::Update()
{
#define egg ((Egg *)this)
  int result;
  egg->Sprite::Update();
  if (egg->timer == 0)
  {
    result = egg->kind;
    egg->y += result;
    if (egg->y > 450)
    {
      ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->snd624), egg->x);
      result = (int)Sprite_Get(g_ctx->eggSpr, 1);
      egg->chain = (void *)result;
      egg->timer = 1;
    }
    return;
  }
  ++egg->timer;
  if (egg->timer == 50) egg->disposed = 1;
}

#undef egg

/* --- 0x4042D0..0x4050FF: Player + collisions --- */

/* ==== player_ship_ctor.cpp ==== */
/* RandInit(): prototype in randstate.hpp */



Player::Player(void *dx, int kind) : Sprite(dx, 0, 0, 0), randState(0, 10, 0, 0)
{
  playerIdx = kind;
  filtX = 320;
  filtY = 400;
  x = filtX;
  y = 500;
  velX = 0;
  tiltFrame = 4;
  chain = Sprite_Get(g_ctx->playerSprites, tiltFrame);
  invulnT = 0;
  shieldT = 50;
  lives = 3;
  weapon = 0;
  missiles = 0;
  hitCount = 0;
  dispScore = score = 0;
  fireHeld = 0;
}/* slot +0x04 of the table above: the body is the member Player::Update()
 * owned by player_update.cpp; only the declaration is here so this unit's
 * table slot resolves to the other unit's definition. */


/* ==== player_update.cpp ==== */
/* Player_Update @0x404410 (0xA62 = 2658 B) - ship controller.
 *
 * Four source facts carry the whole row (measured, see REPORT.md):
 *  1. `g_ctx` is walked DIRECTLY (no `AppCtx **pp = &g_ctx` local).  BCC32 then
 *     keeps the ADDRESS of the global in esi and initialises it in the
 *     prologue, which is what puts `mov esi,<g_ctx>` before
 *     `mov edi,[ebp+8]` and before __InitExceptBlockLDTC.
 *  2. The two high-level bullet spawns (`weapon >= 4`, `weapon >= 6`) read the
 *     new object back out of a stack slot: `void *volatile bN; bN = new ...;
 *     List_Append(list, bN);`  Those four slots are -0x60..-0x6c, i.e. the
 *     whole 16-byte frame difference (playbook 82).
 *  3. `int step = abs(4 - tiltFrame) / 2;` -- BCC32 inlines `abs(int)` as
 *     `cdq / xor eax,edx / sub eax,edx`; plain `(4 - tiltFrame) / 2` emits
 *     4 instructions fewer.
 *  4. The cheat keys are two INDEPENDENT `if (cheat101 && kh(n))` statements,
 *     not one `if (cheat101) { ... }` wrapper (each re-tests cheat101).
 *  5. (new, r6) A `new` whose result is handed to List_Append must be a NAMED
 *     TYPED local assigned in its OWN statement --
 *         Explosion *p1;  p1 = new Explosion(...);  List_Append(&..., p1);
 *     -- when the binary both (a) re-derives `g_ctx->world` (via `[esi]`, twice)
 *     after the ctor and (b) still emits the enclosing block's exit EH reset
 *     `mov WORD [ebp-0x44],0x0`.  Inline `new` in the call makes BCC32 CSE
 *     `g_ctx->world` into ebx (a callee-saved register) across operator new /
 *     ctor / List_Append; the *initialised* declaration `Explosion *p1 = new
 *     ...` breaks the CSE but silently drops the block-exit EH reset (29 states
 *     instead of 30); declaration-then-assignment gives both.  +14 instructions,
 *     774 -> 789/799, and the EH ladder becomes 30/30 identical.
 *  6. (r15) The LAST 10 differences were NOT a 56/61 dead end.  They were the
 *     four `weapon >= 4` / `weapon >= 6` bullet-spawn temps spelled
 *     `void *volatile bN;`.  `volatile` buys the frame home (-0x60..-0x6c) but
 *     its qualifier also rolls the cyclic allocator to a phase that makes the
 *     scheduler emit the *dependent* load immediately, in nine independent
 *     load-use gaps (insn 18/37/56/442/455/575/615/643/678) and one `cmp
 *     [edi+0xbc],0` after `pop ecx` instead of before it.
 *     The same memory home WITHOUT the qualifier is the PLAYBOOK 99b
 *     one-member aggregate, assigned in its own statement and read back in the
 *     next:
 *         struct SV { void *v; } s1, s2;
 *         s1.v = new Bullet(...);
 *         List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor, s1.v);
 *     Aggregate lvalues cannot live in registers, so the binary's
 *     `mov [ebp-0x60],eax / mov edx,[ebp-0x60]` is preserved, but the absent
 *     `volatile` restores the binary's scheduling phase.  Byte-exact:
 *     EQUAL(code), 799 == 799 instructions, 2658 == 2658 B, frame 0x94,
 *     [ebp-N] census identical, EH ladder 30/30.  (A typed aggregate
 *     `struct SB { Bullet *v; }` is equally exact.)
 */

#define LVL ((UveDX *)owner)
#define SND656 (*(void **)((char *)g_ctx + 0x290))   /* ctxdecl has no name at +0x290 */

/* ---------- engine classes: verbatim from player_ship_ctor.cpp ---------- */
/* RandInit(): prototype in randstate.hpp */





/* ---------- engine data walked through ship->owner ---------- */

/* ---------- key tables (slot-indexed arrays) ---------- */
extern "C" int g_keyMoveLeftA[], g_keyMoveLeftB[], g_keyMoveRightA[], g_keyMoveRightB[];
extern "C" int g_keyFireA[], g_keyFireB[], g_keyMissileA[], g_keyMissileB[];

/* ---------- callees ---------- */

/* PlayerCollide_*, MissileHit_Scan: apidecl.h */

/* ---------- inlined key helpers (members: `this` stays in edi, no param copy) ---------- */
inline bool Player::kd(int *tbl)
{
  return ((((UveInput *)((UveDX *)owner)->input)->keys[tbl[playerIdx]]) & 0x80) != 0;
}
inline bool Player::ke(int *tbl)
{
  int k = tbl[playerIdx];
  UveInput *in = (UveInput *)((UveDX *)owner)->input;
  return (in->keys[k] & 0x80) != 0 && (in->prev[k] & 0x80) == 0;
}
inline bool Player::kh(int k)
{
  UveInput *in = (UveInput *)((UveDX *)owner)->input;
  return (in->keys[k] & 0x80) != 0 && (in->prev[k] & 0x80) == 0;
}

/* 0x404410 is slot [4] of the VMT the Player ctor installs (0x4506CC), so
 * the row is the class's own member function; `ship->` became plain member
 * access, which is also what makes BCC32 hoist `this` into ebx like the
 * shipped body. */
void Player::Update()
{
  if (invulnT > 0)
  {
    --invulnT;
    return;
  }

  if (kd(g_keyMoveLeftA) || kd(g_keyMoveLeftB))
  {
    velX -= 3;
    tiltFrame -= 2;
  }
  if (kd(g_keyMoveRightA) || kd(g_keyMoveRightB))
  {
    velX += 3;
    tiltFrame += 2;
  }

  {
    bool fire = ke(g_keyFireA) || ke(g_keyFireB);
    if (fire && !fireHeld)
    {
      ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->snd640), x);
      y += 10;

      if (weapon != 1 && weapon != 4 && weapon != 6)
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                    new Bullet(owner, playerIdx, x, y - 20, 0));
      if (weapon == 1 || weapon == 2)
      {
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                    new Bullet(owner, playerIdx, x - 10, y - 10, 0));
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                    new Bullet(owner, playerIdx, x + 10, y - 10, 0));
      }
      if (weapon >= 3)
      {
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                    new Bullet(owner, playerIdx, x - 10, y - 15, 248));
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                    new Bullet(owner, playerIdx, x + 10, y - 15, 8));
      }
      if (weapon >= 4)
      {
        struct SV { void *v; } s1, s2;
        s1.v = new Bullet(owner, playerIdx, x - 20, y - 10, 240);
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor, s1.v);
        s2.v = new Bullet(owner, playerIdx, x + 20, y - 10, 16);
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor, s2.v);
      }
      if (weapon >= 6)
      {
        struct SV { void *v; } s3, s4;
        s3.v = new Bullet(owner, playerIdx, x - 5, y - 18, 252);
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor, s3.v);
        s4.v = new Bullet(owner, playerIdx, x + 5, y - 18, 4);
        List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor, s4.v);
      }
    }
    fireHeld = fire;
  }

  if (missiles > 0 &&
      (ke(g_keyMissileA) || ke(g_keyMissileB)))
  {
    List_Append(&((UveListOwner *)g_ctx->world->bulletList)->anchor,
                new Missile(owner, playerIdx, x, y));
    ((App *)g_ctx)->PlaySoundAt((Sound *)g_ctx->snd656, x);
    --missiles;
  }

  if (g_ctx->world->cheat101 && kh(65))
  {
    ++weapon;
    ++missiles;
  }
  if (g_ctx->world->cheat101 && kh(66))
    ++lives;

  if (velX > 0) --velX;
  if (velX < 0) ++velX;
  if (tiltFrame > 4) --tiltFrame;
  if (tiltFrame < 4) ++tiltFrame;
  if (velX < -10) velX = -10;
  if (velX > 10) velX = 10;
  if (tiltFrame < 0) tiltFrame = 0;
  if (tiltFrame > 8) tiltFrame = 8;

  filtX += velX;
  if (filtX < 20) filtX = 20;
  if (filtX > 620) filtX = 620;

  chain = Sprite_Get(g_ctx->playerSprites, tiltFrame);
  x = (x + filtX) / 2;
  y = (y + filtY) / 2;

  {
    int step = abs(4 - tiltFrame) / 2;
    int span = 10 - step;
    SpriteBlt(Sprite_Get(g_ctx->exhaustSpr,
                         2 * playerIdx + ((UveDX *)owner)->tick108 % 2),
              ((UveDX *)owner)->surf28, x - span, y + 12, 0, 0, 1.0);
    SpriteBlt(Sprite_Get(g_ctx->exhaustSpr,
                         2 * playerIdx + ((UveDX *)owner)->tick108 % 2),
              ((UveDX *)owner)->surf28, span + x, y + 12, 0, 0, 1.0);
  }

  if (shieldT > 0)
  {
    --shieldT;
    PingPong((int *)&randState);
    SpriteBlt(Sprite_Get(g_ctx->shieldSpr, randState.cur),
              ((UveDX *)owner)->surf28, x, y, 0, 0, 1.0);
  }

  Sprite::Update();

  if (((int *)g_ctx->world->enemyList)[0x20 / 4] == 3   /* WaveController state at +0x20 */)
  {
    Explosion *p1; Explosion *p2;
    p1 = new Explosion(owner, x - 10, y + 18, 10, 0x500, 0x80, 0x20, 1);
    List_Append(&((UveListOwner *)g_ctx->world->exhaustList)->anchor, p1);
    p2 = new Explosion(owner, x + 10, y + 18, 10, 0x500, 0x80, 0x20, 1);
    List_Append(&((UveListOwner *)g_ctx->world->exhaustList)->anchor, p2);
  }

  PlayerCollide_Pickups(this);
  if (!shieldT)
  {
    PlayerCollide_Enemies(this);
    PlayerCollide_Bullets(this);
  }
  MissileHit_Scan(this);

  dispScore = (dispScore + score) / 2;
  if (dispScore == score - 1)
    dispScore = score;
}

#undef LVL
#undef SND656

/* ==== collide_enemies.cpp ==== */




extern "C" void PlayerCollide_Enemies(void *player);
extern "C" void PlayerCollide_Enemies(void *player)
{
  ListIter it((char *)g_ctx->world->enemyList + 0x14);
  while (it)
  {
    Sprite *cur = (Sprite *)*it;
    ++it;
    if (Sprite_hit(cur, player))
    {
      ((Enemy *)cur)->KillOnTouch(*(int *)((char *)player + 0xA0));
      return;
    }
  }
}

/* ==== collide_bullets.cpp ==== */
class Player;
extern "C" void Player_TakeHit(Player *p);   /* merge R11: Player* spelling matches the FORM1-side definition */   /* players.cpp stub, exported via player_takehit.cpp */



extern "C" void PlayerCollide_Bullets(void *player);
extern "C" void PlayerCollide_Bullets(void *player)
{
  ListIter it((char *)g_ctx->world->enemyBulletList + 0x14);
  while (it)
  {
    Sprite *cur = (Sprite *)*it;
    ++it;
    if (Sprite_hit(cur, player))
    {
      cur->disposed = 1;
      Player_TakeHit((Player *)player);   /* cast: void*->Player* (merge R11) */
      return;
    }
  }
}

/* ==== player_collide_pickups.cpp ==== */
/* 0x404F34 PlayerCollide_Pickups - 207 B, instruction-exact.
 *
 * Pickup collision: scan the pickup list, and on a hit play the pickup sound
 * (inlined UveSound::play: three __stdcall COM virtuals guarded by
 * owner->flag3d / com), kill the pickup and bump the player's weapon level.
 *
 * Two shape details:
 *  - the sound's COM interface methods are __stdcall (no stack cleanup after
 *    the calls in the binary);
 *  - the player pointer is re-bound to a local `p` before the loop, which is
 *    what makes BCC put it in esi instead of edi.
 */


extern "C" void PlayerCollide_Pickups(void *player_);
extern "C" void PlayerCollide_Pickups(void *player_)
{
#define player ((Player *)player_)
  Player *p = player;
  ListIter it((char *)g_ctx->world->pickupList + 0x14);
  while (it)
  {
    Sprite *cur = (Sprite *)*it;
    ++it;
    if (Sprite_hit(cur, p))
    {
      g_ctx->snd612->play();
      cur->disposed = 1;
      p->weapon++;
      if (p->weapon < 0) p->weapon = 0;
      return;
    }
  }
}

#undef player

/* ==== missile_hitscan.cpp ==== */
/* 0x405004 MissileHit_Scan - 251 B, instruction-exact.
 *
 * Missile-vs-enemy scan over the missile list: on a hit play the impact
 * sound, kill the missile, add 200 score and count the hit; every 25th hit
 * resets the counter, plays the pickup sound (inlined UveSound::play) and
 * grants a missile.
 */


extern "C" void MissileHit_Scan(void *player_);
extern "C" void MissileHit_Scan(void *player_)
{
#define player ((Player *)player_)
  Player *p = player;
  ListIter it((char *)g_ctx->world->missileList + 0x14);
  while (it)
  {
    Sprite *cur = (Sprite *)*it;
    ++it;
    if (Sprite_hit(cur, p))
    {
      ((App *)g_ctx)->PlaySoundAt((Sound *)(g_ctx->snd652), p->x);
      cur->disposed = 1;
      p->score += 200;
      p->hitCount++;
      if (p->hitCount >= 25)
      {
        p->hitCount = 0;
        g_ctx->snd612->play();
        p->missiles++;
      }
      return;
    }
  }
}

#undef player

/* --- 0x405100..0x405EBB: TakeHit, HudMsg, Hud_Draw, HighScoreEditor --- */
static void r54LitArial() { (void)"Arial"; }

/* ==== player_takehit.cpp ==== */
/* Player_TakeHit @0x405100 - 595 B (0x253), 173 instructions - EQUAL(code).
 *
 *   void Player_TakeHit(Player *p)
 *   {
 *     Sound_PlayAt(g_ctx, g_ctx->sound288, p->x);
 *     Smoke *b = new Smoke(p->owner, p->x, p->y, 100, 0x300, 0, 0x100, 1);
 *     List_Append((char *)g_ctx->world->particleList + 0x14, b);
 *     Explosion *a = new Explosion(p->owner, p->x, p->y, 100, 0x300, 0, 0x100, 1);
 *     List_Append((char *)g_ctx->world->particleList + 0x14, a);
 *     switch (rand32() % 3)
 *     {
 *     case 0: ((Messenger *)g_ctx->hud)->setMsg( "oops!", 0, 50, 0); break;
 *     case 1: ((Messenger *)g_ctx->hud)->setMsg( "doh!",  0, 50, 0); break;
 *     case 2: ((Messenger *)g_ctx->hud)->setMsg( "ouch!", 0, 50, 0); break;
 *     }
 *     p->lives--;
 *     p->weapon /= 2;
 *     p->y = 500;
 *     p->invulnT = 50;
 *     p->shieldT = 50;
 *     g_ctx->world->list->shake = 10;
 *   }
 *
 * First body, 162/173 on the first build (the only residue was two wrong struct
 * offsets), then 172/173, then EXACT.  The last instruction is the same EH
 * lever as REGALLOC_PLAYBOOK 9c, in the other direction: the two particle
 * pointers are declared *before* the first `new` and assigned inside
 * (`Explosion *a = 0; Smoke *b = 0;` at the top of the function).  With the
 * declarations at their `new` the switch's closing EH state is written as 0x0
 * where the original writes 0x20 - the level left open by `new Explosion` is
 * the parent of the string-temporary region, so the tidy-up must return to it.
 *
 * Three things came out right first time and are worth recording:
 *  - `HudMsg_Set` takes an `AnsiString` *by value* (hudmsg.cpp is exact), so the
 *    string literal builds a temporary: `lea eax,[ebp-0xC] / call
 *    AnsiString::AnsiString(char*) / mov ecx,[eax] / push ecx`, followed by the
 *    `[ebp-0x1C]` live-temporary counter around the call and the temp's
 *    destructor (`mov edx,2 / call ~AnsiString`).  All of that is automatic.
 *  - the three literals are "oops!" / "doh!" / "ouch!" at 0x44D41A / 0x44D420 /
 *    0x44D425 (the old note had the addresses 15 bytes off, at the tail of the
 *    previous string).
 *  - `g_ctx->world->list->shake = 10` is `[world+0x30]` then `[+0x20]`: the
 *    Background, so `world->list` is a `Background *`, not a `void *`.  Same
 *    field Boss_TakeDamage sets to 20 and Director's case 1/3 sets to -1/-64.
 */

      /* +0x20 */


/* The shipped image carries the 'extra life!' literal next to oops!/doh!/ouch!
 * (0x44D42B), unreferenced by any code (Update 96: no pointer or immediate
 * anywhere in the image) - an orphan in the shipped Unit1 pool.  unit_ui.cpp's
 * kLitExtraLife pad now supplies the one pool copy at the shipped intra-pool
 * offset (+0x17); this file-scope array was a SECOND copy at the block start
 * and is removed (contentshape 2026-12-09). */

/* Explosion: one declaration, in particles.hpp */

/* Sound_PlayAt(): prototype in apidecl.h */
/* List_Append(): prototype in apidecl.h */
/* rand32(): prototype in apidecl.h */
/* Messenger::setMsg (0x405354) - this declaration serves director_update.cpp and
 * helpoverlay_update.cpp too, because unit_main.cpp includes all three. */

extern "C" void Player_TakeHit(Player *p);   /* dllexport decl: exports the players.cpp stub */
void Player_TakeHit(Player *p)
{
  Explosion *a = 0;
  Smoke *b = 0;

  ((App *)g_ctx)->PlaySoundAt((Sound *)g_ctx->sound288, p->x);

  b = new Smoke(p->owner, p->x, p->y, 100, 0x300, 0, 0x100, 1);
  List_Append((char *)g_ctx->world->particleList + 0x14, b);
  a = new Explosion(p->owner, p->x, p->y, 100, 0x300, 0, 0x100, 1);
  List_Append((char *)g_ctx->world->particleList + 0x14, a);

  switch (rand32() % 3)
  {
  case 0: ((Messenger *)g_ctx->hud)->setMsg( "oops!", 0, 50, 0); break;
  case 1: ((Messenger *)g_ctx->hud)->setMsg( "doh!", 0, 50, 0); break;
  case 2: ((Messenger *)g_ctx->hud)->setMsg( "ouch!", 0, 50, 0); break;
  }

  p->lives--;
  p->weapon /= 2;
  p->y = 500;
  p->invulnT = 50;
  p->shieldT = 50;
  g_ctx->world->list->shake = 10;
}
/* Messenger::setMsg is inline in messenger.hpp (emitted here at 0x405354) */

/* ==== hud_draw.cpp ==== */

#pragma link "VCL35.LIB"

/* 0x4053C0 draws this ship's lives/missiles/score, i.e. it is a Player
 * method.  Plain member access (no `ship` alias) keeps the register choice. */

extern "C" void * __fastcall Sprite_Get(void *set, int idx);


void Player::draw()
{
  int dir = playerIdx == 0 ? 10 : -10;
  for (int i = 0; i < lives; i++)
    SpriteBlt((Surface *)g_ctx->heartSpr, ((UveDX *)owner)->surf28,
              590 * playerIdx + 12 * i + 10, 15, 0, 0, 1.0);
  for (int j = 0; j < missiles; j++)
    SpriteBlt((Surface *)Sprite_Get(g_ctx->missileSpr, 0), ((UveDX *)owner)->surf28,
              620 * playerIdx + dir * j + 10, 460, 0, 0, 1.0);
  if (!playerIdx)
  {
    DrawText_Centered(g_ctx->fontBig, ((UveDX *)owner)->surf28,
                      540 * playerIdx + 50, 8, AnsiString(dispScore), 0);
  }
  else
  {
    DrawText_Centered(g_ctx->fontBig, ((UveDX *)owner)->surf28,
                      540 * playerIdx + 50 -
                          ((SpriteFont *)g_ctx->fontBig)->measure(AnsiString(dispScore)),
                      8, AnsiString(dispScore), 0);
  }
}
static void r54LitExtra() { (void)"extra life!"; }
HighScoreEditor::HighScoreEditor(void *dx, int idx, int sc) : UveBase(dx)
{
  name = "";
  slot = idx;
  score = sc;
  cursorX = cursorY = 0;
}

/* ==== hiscore_entry_tick.cpp ==== */
/* HiscoreEntry_Tick @0x4056A0 - 2076 B, 657 instructions - EQUAL(code).
 *
 *   int HiscoreEntry_Tick(HiscoreEntry *p)      // p in ebx, no cdecl params read
 *
 * The high-score name-entry screen: four direction "edge" checks move a 6x5
 * cursor, Enter types the cell character / deletes / commits, then a GDI
 * RoundRect grid and two centred captions are drawn.
 *
 * Layout (all proved from the byte stream, not the decompile):
 *   +0x0C Level *((Level *)owner)        +0x10 disposed   +0x14 AnsiString name
 *   +0x18 cursorX  +0x1C cursorY  +0x20 slot  +0x24 score
 *   Level: +0x28 dst Surface, +0x34 UveInput, +0x6C tick108
 *   g_ctx:  +0x264 snd612, +0x280 snd640, +0x298 ((Level *)owner), +0x2A8 surf680 name caption, +0x2AC fontBig,
 *           (fontSmall lives elsewhere; binary: +0x2A8=surf680 name caption, +0x2AC=fontBig)
 *
 * Structural levers (each measured; see the notes at the bottom):
 *   1. the 10 key tests are a MEMBER inline `bool edge(const int*)` - the
 *      `xor eax,eax / mov eax,1 / test al,al` materialisation in the binary is
 *      what a bool-returning inline produces; a macro or a free function gives
 *      direct branches (374/657 and 425/657 respectively, vs 657).
 *   2. inside `edge`, `int k = tbl[slot];` must come BEFORE `UveInput *in =
 *      ((Level *)owner)->input;`.  With `in` first BCC32 colours tbl[slot] into esi and
 *      the whole body shifts one register (466/657).
 *   3. the Enter branch is written ELSE-FIRST (`cursorY < 4 || cursorX < 3`
 *      first).  Written `>= 4 && >= 3` first, BCC32 lays the two blocks out in
 *      the other order and 586 -> 637 of 657 fall into place from that alone.
 *   4. `name += ch`, NOT `name += AnsiString(ch)`.  The AnsiString(char) call
 *      at 0x405963 is operator+=(char)'s OWN inline temp; spelling the
 *      conversion explicitly costs one `mov edx,eax` (playbook 57's eax-reuse
 *      wall) where the binary re-derives `lea edx,[ebp-0x4]` - exactly the 1
 *      byte that made the body 2075 instead of 2076.
 *   5. the two GDI vtable casts inline `p->((Level *)owner)->dst->ddsurf` instead of a
 *      `void *ddsurf` local: a local costs a frame slot (-0x78) and an extra
 *      load, 594 -> 614.
 *   6. `AnsiString("well done! ") + p->score + " points!"` - the numeric ->
 *      AnsiString conversion must be IMPLICIT inside the `+` chain, and the
 *      leading literal must be an explicit AnsiString (playbook 13b/74b/83).
 *   7. `6 * k + m + 97` in the grid loop and `6 * cursorY + cursorX + 97` in
 *      the entry branch: the multiply has to lead so the `add al,dl` byte-form
 *      lands on the second term.
 *   8. the Del branch is `name.SubString(1, name.Length()-1)` (two Length()
 *      calls), guarded by `Length() > 0`; the decompile's `name[n-1]=0` is a
 *      misreading.
 *   9. no `return` statement - the tail has no `xor eax,eax`, the function
 *      leaves whatever eax holds.
 *
 * The key-map tables are per-slot dword pairs at 0x44D2DC..0x44D324; they are
 * data, so the model only has to reach them through `tbl[slot]` (true array
 * indexing, KEEP).  Their contents never reach the instruction stream.
 */


struct Level
{
  char pad0[0x28];
  Surface *dst;                /* +0x28 */
  char pad1[0x34 - 0x2c];
  UveInput *input;             /* +0x34 */
  char pad2[0x6c - 0x38];
  int tick108;                 /* +0x6c */
};


/* Unpanned COM play: stop, rewind, play(0,0,0).  Instruction-exact as an
 * inline here and in HiscoreState_Update (0x408F30). */



/* 0x4056A0 is slot [4] of the table whose owner this build calls HighScoreEditor (the ctor
 * at 0x4055B8 stores 0x450694), so the row is HighScoreEditor::Update() - the name the table
 * slot in unit_game1.cpp resolves to, with no forwarder left between them.
 * Plain member access (not a `p->` parameter) is what keeps BCC32's register
 * choice identical to the shipped body; the method is non-virtual in this view,
 * so `vmt` stays an explicit member and the offsets are unchanged. */

/* Per-slot key maps (0x44D2DC..0x44D324).  Array indexing by slot is real. */
/* R54: shipped key pairs are ONE initialized _DATA piece in the entity
 * globals (ship .data+0x2DC.., 12 pairs), not form1-local copies.
 * Alias the t* names to gamedata's g_key* tables (values identical:
 * LeftA=MoveLeftA{30,75} LeftB=MoveRightA{30,203} RightA=MoveLeftB
 * {32,77} RightB=MoveRightB{32,205} Up/Down=g_keyUp/DownA/B
 * EnterA/B=g_keyFireA/B). Requires gen_seg_r53 e_keys96 definitions. */
extern "C" int g_keyMoveLeftA[2], g_keyMoveLeftB[2], g_keyMoveRightA[2], g_keyMoveRightB[2];
extern "C" int g_keyUpA[2], g_keyUpB[2], g_keyDownA[2], g_keyDownB[2];
extern "C" int g_keyFireA[2], g_keyFireB[2];
#define tLeftA  g_keyMoveLeftA
#define tLeftB  g_keyMoveLeftB
#define tRightA g_keyMoveRightA
#define tRightB g_keyMoveRightB
#define tUpA    g_keyUpA
#define tUpB    g_keyUpB
#define tDownA  g_keyDownA
#define tDownB  g_keyDownB
#define tEnterA g_keyFireA
#define tEnterB g_keyFireB

/* DrawText_Centered(): prototype in apidecl.h */
/* Hiscore_Insert(): prototype in apidecl.h */

void HighScoreEditor::Update()
{
  HDC hdc;
  int sz = 38;    /* cell side  */
  int x0 = 70;    /* grid origin */
  int y0 = 200;

  if (edge(tLeftA)  || edge(tLeftB))  cursorX--;
  if (edge(tRightA) || edge(tRightB)) cursorX++;
  if (edge(tUpA)    || edge(tUpB))    cursorY--;
  if (edge(tDownA)  || edge(tDownB))  cursorY++;
  if (cursorX < 0) cursorX += 6;
  if (cursorX > 5) cursorX -= 6;
  if (cursorY < 0) cursorY += 5;
  if (cursorY > 4) cursorY -= 5;
  if (cursorY == 4)                          /* last row: del/end only */
  {
    if (cursorX < 0) cursorX = 0;
    if (cursorX > 4) cursorX = 4;
  }

  if (edge(tEnterA) || edge(tEnterB))
  {
    if (cursorY < 4 || cursorX < 3)       /* letter cell */
    {
      char ch = (char)(6 * cursorY + cursorX + 97);
      if (cursorY == 4 && cursorX == 2) ch = ' ';
      if (name.Length() < 10) name += ch;  /* operator+=(char) */
      g_ctx->snd640->play();
    }
    else if (cursorX == 3)                   /* del */
    {
      if (name.Length() > 0)
        name = name.SubString(1, name.Length() - 1);
    }
    else if (cursorX == 4)                   /* end */
    {
      g_ctx->snd612->play();
      Hiscore_Insert(g_ctx->world, name, score);
      disposed = 1;
    }
  }

  /* GDI letter grid on the back buffer. */
  {
    if (!((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)((Level *)owner)->dst->ddsurf)[68 / 4])
          (((Level *)owner)->dst->ddsurf, &hdc))
    {
      SelectObject(hdc, GetStockObject(6));                       /* outline pen */
      for (int i = 0; i < 5; i++)
        for (int j = 0; j < 6; j++)
          if (i < 4 || j < 5)
          {
            /* the cursor cell flashes on even ticks */
            if (j == cursorX && i == cursorY && (((Level *)owner)->tick108 % 2) == 0)
              SelectObject(hdc, GetStockObject(0));
            else
              SelectObject(hdc, GetStockObject(5));
            RoundRect(hdc, 270 * slot + x0 + 40 * j, 40 * i + y0,
                      270 * slot + x0 + 40 * j + sz, 40 * i + y0 + sz, 10, 10);
          }
      ((HRESULT (__stdcall *)(void *, HDC))(*(void ***)((Level *)owner)->dst->ddsurf)[104 / 4])
        (((Level *)owner)->dst->ddsurf, hdc);
    }
  }

  DrawText_Centered(g_ctx->fontBig, ((Level *)owner)->dst, 270 * slot + x0, y0 - 60,
                    AnsiString("well done! ") + score + " points!", 0);
  DrawText_Centered(g_ctx->surf680, ((Level *)owner)->dst, 270 * slot + x0, y0 - 40,
                    name, 0);

  for (int k = 0; k < 5; k++)                     /* cell labels */
    for (int m = 0; m < 6; m++)
      if (k < 4 || m < 3)
      {
        char cc = (char)(6 * k + m + 97);
        if (k == 4 && m == 2) cc = ' ';
        DrawText_Centered(g_ctx->fontBig, ((Level *)owner)->dst,
                          270 * slot + x0 + 40 * m + 15, 40 * k + y0 + 11, cc, 0);
      }
      else if (m == 3)
        DrawText_Centered(g_ctx->fontBig, ((Level *)owner)->dst,
                          270 * slot + x0 + 40 * m + 10, 40 * k + y0 + 11, "del", 0);
      else if (m == 4)
        DrawText_Centered(g_ctx->fontBig, ((Level *)owner)->dst,
                          270 * slot + x0 + 40 * m + 10, 40 * k + y0 + 11, "end", 0);
}

#undef tLeftA
#undef tRightA
#undef tEnterA
#undef tLeftB
#undef tRightB
#undef tEnterB

/* --- 0x405EBC..0x4064C3: Explosion & Smoke --- */

/* ==== particlea_ctor.cpp ==== */
/* 0x405EBC Explosion::Explosion - 392 B, 126 instructions.  EQUAL(code) + EQUAL(norm).
 *
 *   Explosion::Explosion(void *world, int x, int y, int count_, int speedMax,
 *                        int angleBase, int spread, unsigned char alpha_)
 *     : UveBase(world)
 *   {
 *     if (!spread) spread = 2;
 *     count = count_;
 *     alpha = alpha_;
 *     int sp0, off, ang, n, speed;                 // C89 hoist - this is what matches
 *     for (int i = 0; i < count; i++)
 *     {
 *       el[i].x = x;
 *       el[i].y = y;
 *       sp0   = spread;
 *       off   = (sp0 ? rand32() % sp0 : 0) - spread / 2;
 *       ang   = angleBase + off;
 *       if (ang < 0) ang += 0x100;
 *       if (ang > 0xFF) ang -= 0x100;
 *       n     = speedMax - 1;
 *       speed = (n ? rand32() % n : 0) + 1;
 *       if (spread != 0x100)
 *         speed = (int)(speed * (1.0f - fabs((double)off / (double)(spread / 2))));
 *       el[i].vx = speed * g_cos[ang];
 *       el[i].vy = speed * g_sin[ang];
 *       el[i].speed = speed;
 *     }
 *   }
 *
 * Three source details, each measured (playbook 46/47):
 * 1. the temporaries are declared ONCE before the loop (C89 style) while `i` stays in the
 *    for-init.  Hoisting `i` as well moves `xor ebx,ebx` (121), hoisting nothing leaves three
 *    EH-state stores instead of the binary's two (124);
 * 2. each ternary is fused with the arithmetic that follows it, or the compiler stores 0 and then
 *    read-modify-writes memory;
 * 3. the divisor inside the ternary is the named local `sp0`, but the `- spread / 2` step uses the
 *    *parameter*; `sp0 / 2` there costs three more edits.
 */





/* rand32(): apidecl.h (long) */

Explosion::Explosion(void *world, int x, int y, int count_, int speedMax,
                     int angleBase, int spread, unsigned char alpha_)
  : UveBase(world)
{
  if (!spread) spread = 2;
  count = count_;
  alpha = alpha_;
  int sp0, off, ang, n, speed;
  for (int i = 0; i < count; i++)
  {
    el[i].x = x;
    el[i].y = y;
    sp0 = spread;
    off = (sp0 ? rand32() % sp0 : 0) - spread / 2;
    ang = angleBase + off;
    if (ang < 0) ang += 0x100;
    if (ang > 0xFF) ang -= 0x100;
    n = speedMax - 1;
    speed = (n ? rand32() % n : 0) + 1;
    if (spread != 0x100)
      speed = (int)(speed * (1.0f - fabs((double)off / (double)(spread / 2))));
    el[i].vx = speed * g_cos[ang];
    el[i].vy = speed * g_sin[ang];
    el[i].speed = speed;
  }
}


/* ==== particlea_update.cpp ==== */


void Explosion::Update()
{
  Sprite sprite(this->owner, 0, 0, 0);
  int frame;
  unsigned char alive = 0;
  for (int i = 0; i < this->count; i++)
  {
    if (this->el[i].life > 0)
    {
      alive = 1;
      this->el[i].x += this->el[i].vx * 0.00390625;
      this->el[i].y += this->el[i].vy * 0.00390625;
      if (this->grav)
        this->el[i].vy += 16.0;
      frame = (1024 - this->el[i].life) / 256 * 32;
      this->el[i].life -= 32;
      sprite.x = (int)this->el[i].x;
      sprite.y = (int)this->el[i].y;
      sprite.chain = Sprite_Get(g_ctx->particleASpr,
                                frame + Angle256(this->el[i].vx, this->el[i].vy) / 8);
      sprite.Sprite::Update();
    }
  }
  if (!alive)
    this->disposed = 1;
}

/* ==== particleb_ctor.cpp ==== */
/* 0x4061F8 Smoke::Smoke - 392 B, 126 instructions.  EQUAL(code) + EQUAL(norm).
 * Identical source to particlea_ctor.cpp (playbook 47); the two classes differ only in name.
 *
 *   Smoke::Smoke(void *world, int x, int y, int count_, int speedMax,
 *                        int angleBase, int spread, unsigned char alpha_)
 *     : UveBase(world)
 *   {
 *     if (!spread) spread = 2;
 *     count = count_;
 *     alpha = alpha_;
 *     int sp0, off, ang, n, speed;                 // C89 hoist - this is what matches
 *     for (int i = 0; i < count; i++)
 *     {
 *       el[i].x = x;
 *       el[i].y = y;
 *       sp0   = spread;
 *       off   = (sp0 ? rand32() % sp0 : 0) - spread / 2;
 *       ang   = angleBase + off;
 *       if (ang < 0) ang += 0x100;
 *       if (ang > 0xFF) ang -= 0x100;
 *       n     = speedMax - 1;
 *       speed = (n ? rand32() % n : 0) + 1;
 *       if (spread != 0x100)
 *         speed = (int)(speed * (1.0f - fabs((double)off / (double)(spread / 2))));
 *       el[i].vx = speed * g_cos[ang];
 *       el[i].vy = speed * g_sin[ang];
 *       el[i].speed = speed;
 *     }
 *   }
 *
 * Three source details, each measured (playbook 46/47):
 * 1. the temporaries are declared ONCE before the loop (C89 style) while `i` stays in the
 *    for-init.  Hoisting `i` as well moves `xor ebx,ebx` (121), hoisting nothing leaves three
 *    EH-state stores instead of the binary's two (124);
 * 2. each ternary is fused with the arithmetic that follows it, or the compiler stores 0 and then
 *    read-modify-writes memory;
 * 3. the divisor inside the ternary is the named local `sp0`, but the `- spread / 2` step uses the
 *    *parameter*; `sp0 / 2` there costs three more edits.
 */





/* rand32(): apidecl.h (long) */

Smoke::Smoke(void *world, int x, int y, int count_, int speedMax,
                     int angleBase, int spread, unsigned char alpha_)
  : UveBase(world)
{
  if (!spread) spread = 2;
  count = count_;
  alpha = alpha_;
  int sp0, off, ang, n, speed;
  for (int i = 0; i < count; i++)
  {
    el[i].x = x;
    el[i].y = y;
    sp0 = spread;
    off = (sp0 ? rand32() % sp0 : 0) - spread / 2;
    ang = angleBase + off;
    if (ang < 0) ang += 0x100;
    if (ang > 0xFF) ang -= 0x100;
    n = speedMax - 1;
    speed = (n ? rand32() % n : 0) + 1;
    if (spread != 0x100)
      speed = (int)(speed * (1.0f - fabs((double)off / (double)(spread / 2))));
    el[i].vx = speed * g_cos[ang];
    el[i].vy = speed * g_sin[ang];
    el[i].speed = speed;
  }
}


/* ==== particleb_update.cpp ==== */


void Smoke::Update()
{
  Sprite sprite(this->owner, 0, 0, 0);
  int frame;
  unsigned char alive = 0;
  for (int i = 0; i < this->count; i++)
  {
    if (this->el[i].life > 0)
    {
      alive = 1;
      this->el[i].x += this->el[i].vx * 0.00390625;
      this->el[i].y += this->el[i].vy * 0.00390625;
      if (this->grav)
        this->el[i].vy += 16.0;
      frame = 20 - this->el[i].life * 20 / 0x500;
      this->el[i].life -= 32;
      sprite.x = (int)this->el[i].x;
      sprite.y = (int)this->el[i].y;
      sprite.chain = Sprite_Get(g_ctx->particleBSpr, frame);
      sprite.Sprite::Update();
    }
  }
  if (!alive)
    this->disposed = 1;
}

/* --- 0x4064C4..0x4066A7: Messenger --- */
Messenger::Messenger(void *dx) : UveBase(dx)
{
  s1 = "";
  s2 = "";
  f1C = f20 = 0;
  f24 = f28 = 0;
}

/* ==== hudtext.cpp ==== */
/* 0x4065E4 is the hud text tick; the row is the class's own member function so
 * the ABI header and this unit agree on one spelling (no `*self` parameter). */
/* RTTI: class Messenger, 52 bytes, VMT 0x450658, base UveBase.  The shipped table is
 * [dtor 0x40E644, Messenger::tick 0x4065E4 at slot 0x45065C], so the class must be
 * polymorphic with both virtuals - messenger.hpp now derives it from UveBase and
 * declares `tick`, which keeps every field offset unchanged (pass 56).  The vtable is
 * emitted here (key function ~Messenger) and the ctor in unit_game1.cpp stores it. */
/* AppCtx comes from ctxdecl.h: the two fonts are +0x2A8 (surf680) and +0x2AC (fontBig). */
/* declared only: the row (260 B @0x416EFC) is owned by drawtext.cpp. */
/* DrawText_Centered(): prototype in apidecl.h */
void Messenger::Update()
{
  if (f24 > 0) f24--;
  else
  {
    if (f1C > 0)
    {
      if (blink1 == 0 || (f1C / blink1 % 2) == 0)
        DrawText_Centered(g_ctx->surf680, *(void **)((char *)owner + 40), 320, 150, s1, 6);
      f1C--;
    }
  }
  if (f28 > 0) f28--;
  else
  {
    if (f20 > 0)
    {
      if (blink2 == 0 || (f20 / blink2 % 2) == 0)
        DrawText_Centered(g_ctx->fontBig, *(void **)((char *)owner + 40), 320, 190, s2, 6);
      f20--;
    }
  }
}

/* --- 0x4066A8..0x40779B: WaveController --- */

/* ==== enemy_mgr_ctor.cpp ==== */
extern "C" void State_Set(void *p, int a, int b);


WaveController::WaveController(void *dx) : UveListOwner(dx), StateBase(0), rand(0, 80, 0, 0)
{
  scrollX = 640;
  scrollY = 0;
  rand.f14 = 0;
  rand.f18 = rand.f1c = 0;
  State_Set((void *)(StateBase *)this, 1, 40);
}

/* slots +0x04 and +0x08 of the shipped VMT.
 *   [4] WaveController::Update   -> owned by enemy_mgr_update.cpp (the real body)
 *   [8] WaveController::Director -> still a forwarder to the Director_Update row
 * Only Director keeps a body here; Update is a plain declaration so this
 * unit's vtable slot resolves to the other unit's definition. */
/* slot [8] body is WaveController::Director(), owned by director_update.cpp; only the
 * declaration is here so this unit's vtable slot resolves to that definition. */


/* ==== enemy_mgr_update.cpp ==== */

struct Inp { char pad[0x44]; unsigned char keys[0x100]; unsigned char prev[0x100]; };
struct OwnerX { char pad[0x34]; Inp *input; };


   /* List::clear, 0x40D84C */


/* 0x4067B0 is slot [4] of VMT 0x450620, so the row is the member function
 * itself (no forwarder): the mangled symbol @WaveController@Update$qv is what the
 * ctor unit's vtable slot references.  `this` arrives exactly where the old
 * first cdecl parameter did, so the body is unchanged. */
void WaveController::Update()
{
  bool empty;
  bool pressed;
  State_Tick((void *)(StateBase *)this);   /* VB::Tick was inline State_Tick(this) */
  rand.f0 = 0x28 - scrollX;    /* viewX */
  rand.f04 = 0x258 - scrollY;  /* viewY */
  PingPong(&rand.f0);
  scrollX = 0x280;
  scrollY = 0;
  UveListOwner::Update();   /* R9: shipped direct call @0x40F70C (push this), qualified suppresses virtual dispatch */
  if (f04 == 4 && isEmpty())
  {
    if (Player_CountActive(g_ctx->world) > 0)
    {
      if (rand.f18 == 9)   /* wave */
        State_Set((void *)(StateBase *)this, 3, 0x32);
      else
        State_Set((void *)(StateBase *)this, 1, 0xA);
    }
  }
  if (g_ctx->world->cheat101)   /* +0x65, the byte the shipped row tests */
  {
    Inp *in = ((OwnerX *)this->owner)->input;
    if ((pressed = ((in->keys[0x40] & 0x80) && ((in->prev[0x40] & 0x80) == 0))))
    {
      ((List *)&this->anchor)->clear();
      State_Set((void *)(StateBase *)this, 1, 0xA);
      return;
    }
  }
}

/* ==== director_update.cpp ==== */
/* Director_Update @0x40689C (0xF00 = 3840 B) - wave / system state machine. */

/* ---------- engine classes: verbatim from player_ship_ctor.cpp / enemy_mgr_ctor.cpp ---------- */




/* ---------- world / ctx data ---------- */
struct UveSlotX { char pad0[0x14]; void *anchor; };
struct EnemyMgrX { char pad0[0x20]; int state04; };

/* GameController (and its +0x30 `list`, a Background) come from worlddecl.h - the
 * shipped module compiled this function beside the class it walks. */
   /* unified AppCtx (was a private view here) */


/* List_Append(): prototype in apidecl.h */

/* ---------- director ---------- */

/* ---------- spawned entity classes ---------- */

/* ---------- callees ---------- */
/* HudBanner_Set(): apidecl.h */
extern "C" void State_Set(void *state, int a, int b);
/* rand32(): prototype in apidecl.h */
/* List_Append(): prototype in apidecl.h */

/* vtbl-interface silence used by cases 3 and 5 (see game_director.c) */
struct DxFlag { char pad0[61]; unsigned char flag3d; };

/* R15 U3: struct UveSoundX DELETED - the objects are Sound (uvedecl.h via ctxdecl.h); calls respelled below. */

/* the POD view's spellings mapped onto wavecontroller.hpp's fields */
#define tick   rand.f14    /* +0x4C */
#define col    rand.f18    /* +0x50 */
#define row    rand.f1c    /* +0x54 */
#define flag72 rand.flag72  /* +0x48, byte store */
#undef tick   /* R47 A: signature name must not expand the field macro */
void WaveController::tick()
#define tick rand.f14   /* R47 A: restore field macro for the body */
{
  /* 102/104: the two sound locals are FUNCTION scope and the case bodies carry
     no braces -- a case-block exit emits a spurious `mov WORD [eH],0` (two of
     them are in the baseline).  They must be TWO locals: a single shared one
     rolls the allocator into the phase that caches the ds:g_ctx VALUE in esi
     (86a/103) and costs 5 instructions at 2 sites. */
  Sound *snd3v, *snd268v;   /* R15 U3: was UveSoundX* */
  int rockKind = (char)((row % 2 == 0) ? 2 : 3);

  switch (f04)
  {
  case 1:                                   /* next wave */
    ++tick;
    flag72 = 0;
    col = (tick - 1) % 10;
    row = (tick - 1) / 10;
    g_ctx->world->list->warpY = -1;
    ((Messenger *)g_ctx->hud)->setMsg( (rand32() % 8) == 0 ? "wake up!" : "get ready!", 0, 50, 0);
    /* the binary builds AnsiString("wave ") then AnsiString(tick) and calls
       operator+(const AnsiString&, const AnsiString&) - i.e. the numeric
       conversion is IMPLICIT (playbook 13b/74b), not IntToStr(). */
    HudBanner_Set((Messenger *)g_ctx->hud, AnsiString("wave ") + tick, 15, 20, 0);
    State_Set((void *)(StateBase *)this, 2, 30);
    break;

  case 2:                                   /* per-sub warnings */
    if (col == 2 || col == 8)
    {
      ((Messenger *)g_ctx->hud)->setMsg( "warning!", 0, 50, 0);
      HudBanner_Set((Messenger *)g_ctx->hud, "asteroids incoming!", 0, 30, 1);
      State_Set((void *)(StateBase *)this, 4, 25);
    }
    if (col == 5)
    {
      ((Messenger *)g_ctx->hud)->setMsg( "brace!", 0, 50, 0);
      HudBanner_Set((Messenger *)g_ctx->hud, "high-speed asteroids incoming!", 0, 30, 1);
      State_Set((void *)(StateBase *)this, 4, 25);
    }
    if (col == 6)
    {
      HudBanner_Set((Messenger *)g_ctx->hud, "be quick or be dead", 0, 30, 1);
      State_Set((void *)(StateBase *)this, 4, 25);
    }
    if (col == 9)
    {
      HudBanner_Set((Messenger *)g_ctx->hud, "show'em who's boss!", 0, 30, 1);
      State_Set((void *)(StateBase *)this, 4, 25);
    }
    State_Set((void *)(StateBase *)this, 4, 1);
    break;

  case 3:                                   /* system clear */
    snd3v = (Sound *)   /* R15 U3 */g_ctx->snd3;
    if (((SoundOwner *)snd3v->owner)->flag3d   /* R15 U3: DxFlag flag3d@+0x3D == SoundOwner */)
    {
      if (((SoundOwner *)snd3v->owner)->flag3d   /* R15 U3: DxFlag flag3d@+0x3D == SoundOwner */ && ((ISoundCom *)snd3v->buf)   /* R15 U3: com@+0x14 == buf, cast to ISoundCom view */) ((ISoundCom *)snd3v->buf)   /* R15 U3: com@+0x14 == buf, cast to ISoundCom view */->v18();
      if ((int)snd3v->buf   /* R15 U3: (int) memory-compare shape preserved on buf */) ((ISoundCom *)snd3v->buf)   /* R15 U3: com@+0x14 == buf, cast to ISoundCom view */->v13(0);
      if (((SoundOwner *)snd3v->owner)->flag3d   /* R15 U3: DxFlag flag3d@+0x3D == SoundOwner */ && ((ISoundCom *)snd3v->buf)   /* R15 U3: com@+0x14 == buf, cast to ISoundCom view */) ((ISoundCom *)snd3v->buf)   /* R15 U3: com@+0x14 == buf, cast to ISoundCom view */->v12(0, 0, 0);
    }
    g_ctx->world->list->warpY = -64;
    ((Messenger *)g_ctx->hud)->setMsg( "system clear!", 0, 50, 1);
    HudBanner_Set((Messenger *)g_ctx->hud, "prepare for warp", 0, 30, 0);
    State_Set((void *)(StateBase *)this, 1, 150);
    break;

  case 4:                                   /* spawners */
    if (col == 0 || col == 1)
    {
      for (int i = 0; i < 40; ++i)
        AddEnt(new Chicken(owner, 60 * (i % 8) + 50, 40 * (i / 8) + 60, 0, 1, i));
    }
    if (col == 2)
    {
      for (int j = 0; j < 15; ++j)
        AddEnt(new Asteroid(owner, (double)(-(rand32() % 640)),
                               (double)(rand32() % 480 - 640), 96, rockKind, 1, 2, row + 5));
      for (int j = 0; j < 5; ++j)
        AddEnt(new Asteroid(owner, (double)(-(rand32() % 640)),
                               (double)(rand32() % 480 - 640), 96, rockKind, 0, 4, row + 10));
    }
    if (col == 3 || col == 4)
    {
      if (row % 2 == 0)
      {
        for (int k = 0; k < row + 25; ++k)
          AddEnt(new Chicken(owner, 0, 0, 3, 4, 0));
      }
      else
      {
        for (int k = 0; k < row + 25; ++k)
          AddEnt(new Chicken(owner, 0, 0, 3, 2, 0));
      }
      AddEnt(new Planet(owner, 320, 200));
    }
    if (col == 5)
    {
      for (int i = 0; i < 15; ++i)
        AddEnt(new Asteroid(owner, (double)(rand32() % 640), (double)(-(rand32() % 300)),
                               128, rockKind, 1, 8, row + 10));
      for (int j = 0; j < 15; ++j)
        AddEnt(new Asteroid(owner, (double)(rand32() % 640),
                               (double)(-1000 - rand32() % 300), 128, rockKind, 1, 8, row + 10));
    }
    if (col == 6)
    {
      for (int i = 0; i < row + 5; ++i)
        AddEnt(new Chicken(owner, 0, 10 * i + 60, 3, 3, i));
    }
    if (col == 7)
    {
      for (int m = 0; row + 3 > m; ++m)
      {
        for (int c = 0; c < 8; ++c)
          AddEnt(new Chicken(owner, 80 * c, -50, 3, 5, 80 * m));
        for (int c2 = 0; c2 < 8; ++c2)
          AddEnt(new Chicken(owner, 80 * c2, -50, 3, 6, 80 * m + 40));
      }
    }
    if (col == 8)
    {
      for (int i = 0; i < 8; ++i)
      {
        AddEnt(new Asteroid(owner, (double)(rand32() % 320), (double)(-(rand32() % 500)),
                               128 - rand32() % 32, rockKind, 1, 5, row + 5));
        AddEnt(new Asteroid(owner, (double)(rand32() % 320 + 320), (double)(-(rand32() % 500)),
                               rand32() % 32 + 128, rockKind, 1, 5, row + 5));
        AddEnt(new Asteroid(owner, (double)(rand32() % 640), (double)(-500 - rand32() % 500),
                               rand32() % 64 + 96, rockKind, 0, 8, row + 5));
      }
    }
    if (col == 9)
    {
      /* 103: a one-member aggregate instead of `Boss *volatile boss` (same
         memory home, same reload, and no volatile token anywhere in the TU --
         see 107: EVERY volatile had to go or the load hoist comes back).  This is the ONE
         append site that keeps the plain List_Append: the binary copies the
         item through a second slot (-0x9c) and builds the anchor with
         `add ebx,0x14` rather than `lea edx,[ebx+0x14]`. */
      struct SV { void *v; } sv;
      sv.v = new Boss(owner, row % 5);
      List_Append(&anchor, sv.v);
    }
    break;

  case 5:                                   /* game over */
    snd268v = (Sound *)   /* R15 U3 */g_ctx->snd268;
    if (((SoundOwner *)snd268v->owner)->flag3d   /* R15 U3 */)
    {
      if (((SoundOwner *)snd268v->owner)->flag3d   /* R15 U3 */ && ((ISoundCom *)snd268v->buf)   /* R15 U3 */) ((ISoundCom *)snd268v->buf)   /* R15 U3 */->v18();
      if ((int)snd268v->buf   /* R15 U3 */) ((ISoundCom *)snd268v->buf)   /* R15 U3 */->v13(0);
      if (((SoundOwner *)snd268v->owner)->flag3d   /* R15 U3 */ && ((ISoundCom *)snd268v->buf)   /* R15 U3 */) ((ISoundCom *)snd268v->buf)   /* R15 U3 */->v12(0, 0, 0);
    }
    ((Messenger *)g_ctx->hud)->setMsg( "game over!", 0, 100, 1);
    State_Set((void *)(StateBase *)this, 6, 100);
    break;

  case 6:
    State_Set((char *)g_ctx->world + 28, 2, 1);
    break;

  }
}

#undef tick
#undef col
#undef row
#undef flag72

#undef tick
#undef col
#undef row
#undef flag72

/* --- 0x40779C..0x4091DB: HudBanner (inline), GameController, Hiscore --- */

/* ==== world_ctor.cpp ==== */
/* World_ctor @0x407808 - 1764 B / 581 instructions.  CLOSED: EQUAL(code),
 * 581 == 581 instructions, frame 0x70 EXACT, [ebp-N] census 100% IDENTICAL.
 *
 * Class model (unchanged, playbook 96): MULTIPLE INHERITANCE, transferred from
 * the closed sibling EnemyMgr_ctor @0x4066A8:
 *
 *   LNode -> UveBase -> UveListOwner (member `P anchor` at +0x14)
 *   GameController : public UveListOwner, public StateBase (StateBase = 2nd base at +0x1c,
 *                                               ctor OUT OF LINE)
 *
 * THE LAST LEVER (this session): the `8B Cx 50` wall was NOT a register
 * phase - it is the *EH/statement scope of the append operand*.
 *
 * The binary's nine append sites are
 *     mov ecx,[new-temp] / mov eax,[this] / mov [eax+0xNN],ecx
 *     mov eax,ecx / push eax                 <-- the "8B C1 50" pair
 *     mov edx,[this] / add edx,0x14 / push edx     (anchor -> edx, eax taken)
 * and BCC32 5.3 only prints the `mov eax,ecx` when the value is *stored to a
 * source object first and read back* as a separate statement:
 *
 *     void *np;
 *     np = (list = new Background(owner));   <-- decl + assignment SEPARATE
 *     List_Append(&anchor, np);                <-- playbook 93 form
 *
 * (`T *p = new ...` in one declaration, the inline assignment-as-argument, the
 * comma form, an inline helper returning its parameter and the typed-parameter
 * variants all coalesce to a bare `push <reg>`; a *block-scope* np also
 * reproduces the pair but buys a block-exit `mov WORD [eH],0xbc`, +1 insn.)
 *
 * Site 9 (f60) is the one site whose operand lives in a FRAME SLOT in the
 * binary: `mov [ebp-0x6c],ecx / mov eax,[ebp-0x6c] / push eax`, i.e. a real
 * memory object stored right after the member store and reloaded for the push.
 * A plain late `void *npv;` is register-coloured (`mov eax,ecx`), a `volatile`
 * one re-phases five early 2-instruction load pairs, and a brace block with
 * either of them adds the block-exit EH store.  The smallest device that gives
 * exactly the store+reload with no footprint is a one-member aggregate, which
 * also keeps the slot layout exact (npv -> -0x6c, the 9th owner spill -0x70).
 *
 * Falsified here (measured, do not re-run): comma with a function-scope np
 * (re-colours every site to `mov ebx,ecx/push ebx`), `(f60 = new .., f60)`
 * (real memory reload of the member), address-taken read `*(void**)&npv`
 * (object DCE'd, 9th owner spill takes -0x6c), initialised declaration
 * `void *npv = (f60 = new ..)` (object DCE'd, +2 insns).
 */

/* --- link-time callees -------------------------------------------------- */
extern "C" void State_Set(void *state, int a, int b);
class HSC;                                  /* hiscores_load.cpp */
void LoadHiscores_HST(HSC *world);

/* --- class model (same skeleton as the closed EnemyMgr_ctor row) -------- */








/* second base at +0x1c; its ctor must be OUT OF LINE (it is a call in the
 * binary) - that call is what the image calls RandState_Init(ptr, 0). */








GameController::GameController(void *dx) : UveListOwner(dx), StateBase(0)
{
  void *np;

  for (int i = 0; i < 2; i++)
    players[i] = 0;

  /* `np` is the operand home of every append below.  It MUST be declared
   * uninitialised and assigned by a SEPARATE statement before the call: that
   * is what keeps the assignment result out of the register that already holds
   * the value, so BCC materialises the argument as `mov eax,ecx / push eax`
   * (and the anchor therefore goes to edx).  Declaring it at function scope is
   * also what keeps it register-coloured - in a block it becomes a frame
   * object and the block exit adds an EH state store. */
  np = (list = new Background(owner));
  List_Append(&anchor, np);

  np = (exhaustList = new UveListOwner(owner));
  List_Append(&anchor, np);

  np = (enemyBulletList = new UveListOwner(owner));
  List_Append(&anchor, np);

  enemyList = 0;

  np = (bulletList = new UveListOwner(owner));
  List_Append(&anchor, np);

  np = (pickupList = new UveListOwner(owner));
  List_Append(&anchor, np);

  np = (missileList = new UveListOwner(owner));
  List_Append(&anchor, np);

  np = (debrisList = new UveListOwner(owner));
  List_Append(&anchor, np);

  np = (particleList = new UveListOwner(owner));
  List_Append(&anchor, np);

  /* site 9: the operand is memory-homed in the binary (-0x6c), so it needs a
   * real object rather than the register-coloured `np`.  See the header. */
  struct SV { void *v; } sv;
  sv.v = (f60 = new UveListOwner(owner));
  List_Append(&anchor, sv.v);

  State_Set((void *)(StateBase *)this, 1, 1);
  cheat100 = 1;
  cheat101 = 0;

  for (int j = 0; j < 5; j++)
  {
    hs_name[j] = "empty";   /* the shipped ctor DOES reference literals (two
                             * vtables + "empty"); the .reloc-authoritative audit
                             * (pass 70) lists "empty" here */
    hs_score[j] = 10000 * (10 - j);
  }

  LoadHiscores_HST((HSC *)this);
  f98 = 0;
}

/* ~GameController is only declared here: defining it would emit @GameController@$bdtr$qv from
 * this TU and steal the World_dtor row from world_dtor.cpp. */
/* R8: StateBase ctor+tick definitions deleted here - the shipped's ONE
 * second-base ctor is 0x4015FC (randstate_ctor.cpp, now spelled StateBase). */
/* P::~P() is only DECLARED here (worlddecl.h): defining it in this TU would emit
 * @P@$bdtr$qv from here.  The definition moved to timer.cpp - in the shipped
 * image the 34-B deleting dtor (0x40d75c, list-clear + flags&1 __rtl_close) is
 * span content of the timer module (OBJECTS.tsv: timer spans 0x40d70c..0x40d780,
 * helper at +0x50), not of this TU. */
/* Background::~Background() is inline in viewdecl.h now */
/* ROUND 4: the empty out-of-line UveSlot dtor definition is deleted with the
 * worlddecl.h declaration (implicit-dtor flatten; see that file). */

/* ==== world_dtor.cpp ==== */





/* the base at +0x04 is the RandState object (ctor @0x4015FC, row in
 * randstate_ctor.cpp); the old `StateBase` name was an invented spelling. */




/* Update()/update() are the class's own virtuals now (helpoverlay_update.cpp and
 * hiscorestate_update.cpp hold the bodies), so the cast-forwarders are gone. */

GameController::~GameController()
{
  ((HSC *)this)->save();
}

/* GameController() with no arguments is not part of the shipped class: World_ctor
 * takes the UveDX pointer (World_ctor @0x407808).  The stub is gone. */

/* ==== game_countactive.cpp ==== */

extern "C" int Player_CountActive(void *W)
{
  GameController *w = (GameController *)W;
  int n = 0;
  for (int i = 0; i < 2; i++)
    if (w->players[i]) n++;
  return n;
}

/* ==== player_spawnslot.cpp ==== */

extern "C" int Player_CountActive(void *w);

extern "C" void Player_SpawnSlot(GameController *w, int slot);
void Player_SpawnSlot(GameController *w, int slot)
{
  if (w->enemyList && ((int *)w->enemyList)[0x20 / 4] == 5) return;
  if (((unsigned char *)&w->f3c)[slot] == 1) return;
  if (Player_CountActive(w) == 0)
  {
    if (w->enemyList)
    {
      ((List *)(&w->anchor))->Remove((ListNode *)(w->enemyList));
      if (w->enemyList) delete (WaveController *)w->enemyList;
      w->enemyList = 0;
    }
    List_InsertAfter(&w->anchor, w->enemyList = new WaveController(w->owner), w->enemyBulletList);
    ((List *)((char *)w->enemyBulletList + 0x14))->clear();
  }
  List_InsertAfter(&w->anchor, w->players[slot] = new Player(w->owner, slot), w->missileList);
  ((unsigned char *)&w->f3c)[slot] = 1;
  g_ctx->sound26c->play();
}

/* ==== helpoverlay_update.cpp ==== */
/* 0x408210 GameController::Update - 3329 B, EQUAL(code) + EQUAL(norm).
 *
 * The shape below is load-bearing; see NOTES_close.md in this directory.
 *   1. every key test is the *indexed* form (keyMap1[i]) with its OWN loop
 *      counter - BCC's strength reduction then builds the walking pointers
 *      (mov esi,keyMap2 / add esi,4) and, when only esi/edi are left, gives
 *      them the registers and spills the counter;
 *   2. the player-slot / join bases are NOT named pointer locals (SLOTP(m) /
 *      ((unsigned char *)&ov->f3c)[m]) - a named `void **slots` costs two `lea`+`mov` and forces
 *      the pad7[m] store through a third induction pointer;
 *   3. state 3 tests the negative first (if (!slots[m])) with the tick test
 *      outside the join test and the fire test as its sibling;
 *   4. `if (p) delete (Disp *)p;` - the explicit test is the double null check
 *      the binary emits (one on the value, one on the delete temp);
 *   5. bool-returning inlines (EdgeDown / KeyHeld / ListEmpty) are what make
 *      BCC *materialise* the bool (xor/setcc + test) instead of branching.
 */


/* MERGE-LANE round 2 (record kill): the polymorphic Disp view is gone - its
 * @Disp@3 DCU-compat record + vtable were ours-only (the shipped emits no such
 * class).  The delete site keeps the identical emitted sequence by casting to
 * UveBase (a surviving polymorphic type with a virtual dtor): BCC32's deleting
 * dtor call is static-type-independent (push 3, push this, call [vptr+0] plus
 * the same EH bookkeeping); only the per-function DC-table's xt pointer
 * changes (@$xt$Disp -> @$xt$UveBase), which is ungated .data. */

extern "C" int g_keyFireA[2], g_keyFireB[2];

extern "C" void State_Tick(void *timer);
extern "C" void State_Set(void *timer, int a, int b);
extern "C" void EntityList_Update(void *entityList);
class GameController;
extern "C" void Player_SpawnSlot(GameController *w, int slot);
extern "C" bool Quit_Confirm(AppCtx *app);

static inline bool KeyHeld(UveInput *in, int k)
{
  return (in->keys[k] & 0x80) != 0;
}

static inline bool ListEmpty(void *list)
{
  return *(int *)((char *)list + 0x14) == 0;
}

static inline bool EdgeDown(UveInput *keys, int k)
{
  return (keys->keys[k] & 0x80) && !(keys->prev[k] & 0x80);
}

void GameController::Update()
{
  GameController *ov = this;
  int i;

  State_Tick(&((StateBase &)*ov));
  ov->UveListOwner::Update();   /* R9: shipped direct call @0x40F70C */
  ++ov->f98;

  if (ov->f04 == 1)
  {
    SpriteBlt(g_ctx->logoSpr, ((UveDX *)ov->owner)->surf28, 320, 75, 0, 0, 1.0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 440, "a-d move left-right", 0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 450, "left shift fires", 0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 460, "left control or s fires missile", 0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 630, 440, "arrows move left-right", 2);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 630, 450, "right shift fires", 2);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 630, 460, "right control or enter fires missile", 2);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 320, 460, "f1 toggles detail level", 6);
    if (ov->f98 / 100 % 2 == 0)
    {
      for (i = 0; i < 5; i++)
      {
        DrawText_Centered(g_ctx->fontBig, ((UveDX *)ov->owner)->surf28, 310, 25 * i + 200, ov->hs_name[i], 2);
        DrawText_Centered(g_ctx->fontBig, ((UveDX *)ov->owner)->surf28, 320, 25 * i + 200, "...", 6);
        DrawText_Centered(g_ctx->fontBig, ((UveDX *)ov->owner)->surf28, 330, 25 * i + 200, ov->hs_score[i], 0);
      }
    }
    else
    {
      if (!(((UveDX *)ov->owner)->tick108 / 8 % 2))
        DrawText_Centered(g_ctx->fontBig, ((UveDX *)ov->owner)->surf28, 320, 250, "press fire to start", 6);
    }
    {
      int n;
      for (n = 0; n < 2; n++)
      {
        if (EdgeDown((UveInput *)((UveDX *)ov->owner)->input, g_keyFireA[n]) || EdgeDown((UveInput *)((UveDX *)ov->owner)->input, g_keyFireB[n]))
        {
          State_Set(&((StateBase &)*ov), 3, 1);
          Player_SpawnSlot(ov, n);
        }
      }
    }
  }
  else if (ov->f04 == 2)
  {
    if (ListEmpty(((char *)ov->f60)))
      State_Set(&((StateBase &)*ov), 1, 1);
  }
  else if (ov->f04 == 3)
  {
    for (int m = 0; m < 2; m++)
    {
      if (!ov->players[m])
      {
        if (!(((UveDX *)ov->owner)->tick108 / 8 % 2))
        {
          if (((unsigned char *)&ov->f3c)[m])
          {
            DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 590 * m + 8, 5, "game over!", 0);
          }
          else
          {
            DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 590 * m + 8, 5, "press fire", 0);
            DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 592 * m + 10, 13, "to join in", 0);
          }
        }
        if (EdgeDown((UveInput *)((UveDX *)ov->owner)->input, g_keyFireA[m]) || EdgeDown((UveInput *)((UveDX *)ov->owner)->input, g_keyFireB[m]))
          Player_SpawnSlot(ov, m);
      }
      else
      {
        ov->players[m]->draw();
        if (ov->players[m]->lives <= 0)
        {
          (&ov->f90)[m] = ov->players[m]->score;
          ((dlist<UveBase> *)(&ov->anchor))->remove((UveBase *)(ov->players[m]));
          if (ov->players[m])
            delete ov->players[m];
          ov->players[m] = 0;
          if (!Player_CountActive(ov))
            State_Set(&((StateBase &)*(WaveController *)ov->enemyList), 5, 1);
        }
      }
    }
    if (g_ctx->world->cheat101 && (WaveController *)ov->enemyList)
    {
      DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 320, 8, AnsiString("wave ") + ((WaveController *)ov->enemyList)->rand.waveTick, 6);
      DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 320, 16, AnsiString("stage ") + ((WaveController *)ov->enemyList)->rand.stageCol, 6);
      DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 320, 24, AnsiString("system ") + ((WaveController *)ov->enemyList)->rand.sysRow, 6);
    }
  }

  if (EdgeDown((UveInput *)((UveDX *)ov->owner)->input, 67) && EdgeDown((UveInput *)((UveDX *)ov->owner)->input, 68))
  {
    ov->cheat101 = !ov->cheat101;
    HudBanner_Set((Messenger *)g_ctx->hud, ov->cheat101 ? "cheat on" : "cheat off", 0, 50, 0);
    ((UveDX *)ov->owner)->f44 = ov->cheat101;
  }
  if (ov->cheat101 && KeyHeld((UveInput *)((UveDX *)ov->owner)->input, 63))
  {
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 50, "f6: skip wave", 0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 60, "f7: more weapons", 0);
    DrawText_Centered(g_ctx->fontSmall, ((UveDX *)ov->owner)->surf28, 10, 70, "f8: extra life", 0);
  }
  if (EdgeDown((UveInput *)((UveDX *)ov->owner)->input, 59))
  {
    ov->detail = !ov->detail;
    ((Messenger *)g_ctx->hud)->setMsg( ov->detail ? "high detail" : "low detail", 0, 50, 0);
  }
  if (EdgeDown((UveInput *)((UveDX *)ov->owner)->input, 1) && Quit_Confirm((AppCtx *)g_ctx))
  {
    if (ov->f04 == 1)
      g_ctx->quit = 1;
    else if (ov->f04 == 3)
      State_Set(&((StateBase &)*ov), 1, 1);
    else if (ov->f04 == 2)
      ((List *)(((char *)ov->f60) + 0x14))->clear();
  }
}

/* ==== hiscorestate_update.cpp ==== */
/* HiscoreState_Update @0x408F30 - 466 B - EQUAL(code), instruction-exact.
 *
 *   void HiscoreState_Update(GameController *s)
 *   {
 *     switch (s->phase)                            // +0x20
 *     {
 *     case 1:
 *       if (!Sound_IsPlaying(((HscAppCtxView *)g_ctx)->sound260))     // g_ctx + 0x260
 *         ((HscAppCtxView *)g_ctx)->sound260->play();                 // the 3 guarded __stdcall COM virtuals
 *       for (int i = 0; i < 2; i++) s->keys[i] = 0;
 *       for (int i = 0; i < 2; i++)
 *         if (s->slots[i])                         // +0x34
 *         {
 *           ((List *)(&s->list14))->Remove((ListNode *)(s->slots[i]));  // +0x14 is the list anchor
 *           if (s->slots[i]) delete s->slots[i];
 *           s->slots[i] = 0;
 *         }
 *       for (int i = 0; i < 2; i++) s->scores[i] = 0;
 *       s->f98 = 0;
 *       break;
 *     case 2:
 *       for (int i = 0; i < 2; i++)
 *         if (s->keys[i] && s->scores[i] > s->threshold)   // +0x8C
 *         {
 *           HighScoreEditor *p = new HighScoreEditor(s->owner, i, s->scores[i]);
 *           List_Append((char *)s->popupHost + 0x14, p);   // +0x60
 *         }
 *       break;
 *     case 3:
 *       ((HscAppCtxView *)g_ctx)->sound260->stop();
 *       break;
 *     }
 *   }
 *
 * This is the third body to come out exact on the *first* structural attempt,
 * and the two things that decided it were both declarations, not shapes:
 *
 *  - `Sound_IsPlaying` returns a BYTE (`test al,al` at the call site, not
 *    `test eax,eax`).  Declaring it `int` - which is what ci_api.h says, and
 *    what game.cpp's own definition uses - costs exactly that one instruction.
 *    The caller-side declaration is what is measured here, so this TU declares
 *    the byte result locally.
 *
 *  - the loop counter has to be declared *inside* each `for`.  With one `int i`
 *    hoisted to the top of the function, `i` is live across the
 *    List_Remove/delete calls in case 1, so BCC32 forces it into a callee-saved
 *    register (ebx) and the whole callee-saved assignment rotates: `s` moves
 *    from esi to edi, `slots` from ebx to esi, `i` from edi to ebx - 21 edit ops
 *    of pure register renaming.  Per-loop declarations make the two call-free
 *    counters (keys/scores) caller-saved (edx) and leave only the case-2 counter
 *    in edi, which is exactly the original's picture: s=esi, slots=ebx, i=edi.
 *    That single change took 21 edit ops to 0.
 *
 * `play()`/`stop()` are the inlines proved in player_collide_pickups.cpp
 * (instruction-exact there), so the COM vtable slot numbers (0x48 / 0x34 / 0x30)
 * are not guesses.  The two EH state writes (`0x14`/`0x8` around the delete,
 * `0x2c`/`0x20` around the new) fall out of the `delete`/`new` expressions; the
 * try-level at 0x14 is also what the `__EH_prolog` at the head of the function
 * is for, so the frame size (0x34) matches too.
 */

extern "C" bool Sound_IsPlaying(Sound *s);



void GameController::tick()
{
  switch (f04)
  {
  case 1:
    if (!Sound_IsPlaying((Sound *)g_ctx->sound260))
      g_ctx->sound260->playLoop();
    for (int i = 0; i < 2; i++) ((unsigned char *)&f3c)[i] = 0;
    for (int i = 0; i < 2; i++)
      if (players[i])
      {
        ((List *)(&anchor))->Remove((ListNode *)(players[i]));
        if (players[i]) delete players[i];
        players[i] = 0;
      }
    for (int i = 0; i < 2; i++) (&f90)[i] = 0;
    f98 = 0;
    break;

  case 2:
    for (int i = 0; i < 2; i++)
      if (((unsigned char *)&f3c)[i] && (&f90)[i] > hs_score[4])
      {
        HighScoreEditor *p = new HighScoreEditor(owner, i, (&f90)[i]);
        List_Append((char *)f60 + 0x14, p);
      }
    break;

  case 3:
    g_ctx->sound260->stop();
    break;
  }
}

/* ==== hiscore_insert.cpp ==== */
/* 0x409104 Hiscore_Insert - 215 B, instruction-exact.
 *
 * High-score table insert: reject when the score is not above the last entry,
 * otherwise shift the tail of the table up by one until the slot is found,
 * store the name and the score, and clamp the slot into 0..4.
 *
 * Two shape details:
 *  - the string copy is a __fastcall helper (dest in eax, src in edx) and the
 *    direction is hs_name[i+1] = hs_name[i];
 *  - the pointer walk must be written `sp += -1;` -- `sp--` makes BCC emit
 *    `sub esi,4` where the binary has `add esi,-4`.
 */




extern "C" void Hiscore_Insert(GameController *w, AnsiString name, int score)
{
  if (w->hs_score[4] > score) return;
  int i = 4;
  int *sp = &w->hs_score[4];
  for (;;)
  {
    if (score <= *sp) break;
    if (i < 4)
    {
      w->hs_name[i + 1] = w->hs_name[i];   /* AnsiString::operator= binds @System@AnsiString@$basg$... */
      sp[1] = sp[0];
    }
    i--;
    sp += -1;
    if (i < 0) break;
  }
  i++;
  if (i < 0) i = 0;
  if (i > 4) i = 4;
  w->hs_name[i] = name;
  w->hs_score[i] = score;
}

extern "C" bool UveFileManager_FindFirst(void *mgr, AnsiString name);
/* --- 0x4091DC..0x4094A3: HSC::save, LoadHiscores_HST --- */
#pragma warn -aus   /* fs = 0 is never read: it only pins fs to esi (REGALLOC_PLAYBOOK 85) */
void HSC::save()
{
  char buf[16];
  TFileStream *fs = 0;
  try { fs = new TFileStream(AnsiString("ChickenInvaders.hst"), fmCreate); }
  catch (Exception *e) { return; }
  if (!fs) return;
  for (int i = 0; i < 5; i++)
  {
    memset(buf, 0, 16);
    char **p = &names[i];
    strcpy(buf, *p ? *p : "");
    fs->Write(buf, 16);
    fs->Write(&scores[i], 4);
  }
  { if (fs) delete fs; }
}

void LoadHiscores_HST(HSC *hs)
{
  if (!UveFileManager_FindFirst(hs->f0C->f38, AnsiString("ChickenInvaders.hst"))) return;
  TFileStream *fs = new TFileStream(AnsiString("ChickenInvaders.hst"), fmOpenRead);
  for (int i = 0; i < 5; i++)
  {
    char b[16];
    fs->Read(b, 16);
    *(AnsiString *)&hs->names[i] = b;
    fs->Read(&hs->scores[i], 4);
  }
  { if (fs) delete fs; }
}

/* --- 0x4094A4..0x40A98F: TForm1 methods + Intro_Play + DelayText ctor --- */
__fastcall TForm1::TForm1(TComponent* Owner) : TForm(Owner) {}

/* ==== form_create.cpp ==== */
/* 0x40956C _TForm1_FormCreate - 70 B, instruction-exact.
 *
 * VCL form constructor body: clears the brush held at +0xC8 and resets the
 * game-state fields.
 *
 * The call at 0x409577 is not game code. Its target, 0x41D808, is
 * Graphics::TBrush::SetStyle - a member of VCL35.LIB built from
 * toolchain/cppbuilder3/SOURCE/VCL/GRAPHICS.PAS:1861:
 *
 *   procedure TBrush.SetStyle(Value: TBrushStyle);
 *   begin GetData(BrushData); BrushData.Style := Value;
 *         if BrushData.Style = bsClear then BrushData.Color := clWhite;
 *         SetData(BrushData); end;
 *
 * That explains every byte of the 52: the 16-byte copy is GetData (0x41D674),
 * the `-1`-looking store is clWhite = TColor($FFFFFF), and SetData (0x41D694)
 * closes it.  The object this TU produces references the library symbol
 * verbatim - @Graphics@TBrush@SetStyle$qqr20Graphics@TBrushStyle - so the body
 * comes from VCL35.LIB and nothing needs stubbing.
 *
 * The enum is declared here, in namespace Graphics and under `#pragma option
 * -b-`, for one reason: Delphi's TBrushStyle is a 1-byte enum ($Z1), so the
 * original call site only loads dl.  BCC32's own Graphics::TBrushStyle is 4
 * bytes (GRAPHICS.HPP), which would emit `mov edx,1` and destroy the row.  With
 * a 1-byte enum the codegen matches *and* the mangled name still ends in
 * `20Graphics@TBrushStyle`, so the linker still takes the library body.
 *
 * Store order matters: f1F0, f1F1, f2B4, f1F2 (as in the binary).
 */
void __fastcall TForm1::FormCreate(System::TObject *Sender)
{
  (void)Sender;
  brush0C8()->Style = Graphics::bsClear;
  dx = 0;
  f1E8 = 0;
  f1EC = 0;
  f1F0 = 0;
  f1F1 = 0;
  f2B4 = 0;
  f1F2 = 0;
}

/* ==== form_destroy.cpp ==== */
void __fastcall TForm1::FormDestroy(System::TObject *Sender)
{
  if (dx)
  {
    delete (UveListOwner *)f1EC;
    delete (UveListOwner *)f1E8;
    delete (UveListOwner *)f1E4;
    delete (UveDX *)dx;
  }
}

/* ==== formactivate.cpp ==== */
/* 0x4096D8  _TForm1_FormActivate  -  674 B  -  EQUAL(code).
 *
 * VCL OnActivate handler: builds the UveDX engine, wires the sound/input
 * subsystems, loads the .dat pack, creates the three entity lists and seeds the
 * RNG from time(0).
 *
 * Register convention: the form callbacks are Delphi `register` calls
 * (__fastcall: this in eax, Sender in edx, unused here).
 *
 * Two shapes decide the whole body:
 *
 * 1. `if (!self->uv) { ... }` - the *braced* form.  `if (self->uv) return;`
 *    makes BCC duplicate the EH restore inline (`mov ecx,[esi] / mov fs:0,ecx /
 *    mov eax,ecx / jmp`) instead of jumping to the shared epilogue: +4
 *    instructions and an `lea esi,[ebp-0x38]` EH-block pointer that the binary
 *    does not have (it addresses the state/counter as [ebp-0x28]/[ebp-0x1c]).
 *
 * 2. The three 0x1C-byte objects are *entity lists* (vmt 0x450644 =
 *    UveListOwner): LNode -> UveBase -> UveListOwner, with the list anchor as a
 *    nested 8-byte MEMBER at +0x14, and that member's own inline, no-argument
 *    ctor.  That sub-object is what produces
 *        mov edi,[ebx+0x1e0]      ; dx needs edi, because ...
 *        mov esi,[ebp-0xc] / add esi,0x14   ; ... esi is the member's `this`
 *        mov [esi],eax / mov [esi+4],edx
 *    plus the third `inc DWORD [ebp-0x1c]` (three sub-object completions ->
 *    `add [ebp-0x1c],0xfffffffd`).  Two plain pointer members of the list
 *    compile to `mov [edx+0x14],ecx / mov [eax+0x18],edx`, cost one
 *    instruction, one `push edi` and the third counter bump.
 *    The member needs an (empty) DESTRUCTOR: without it BCC emits no
 *    `inc [ebp-0x1c]` for the sub-object, so the body is three instructions
 *    (198 vs 201) and nine bytes short and the 674-byte window ends in `nop`s.
 *
 * Everything else is faithful transliteration: `UveFileManager_LoadDat` takes
 * an `AnsiString` BY VALUE, so the literal becomes a temporary
 * (`$bctr$qpcz` into [ebp-8], exception-list `inc/dec [ebp-0x1c]` around the
 * call, `$bdtr` with edx = 2 after it), and `ThreadLocal_Init(time(0))` is
 * `push 0 / call time / pop ecx / push eax`.
 *
 * Frame: 0x38 - [ebp-4] UveDX temp, [ebp-8] AnsiString temp, [ebp-0xc/-0x10/
 * -0x14] the three list temps, [ebp-0x1c] EH counter, [ebp-0x28] EH state,
 * [ebp-0x38] EH block.  EH states in source order: 0x14, 0x8 (new UveDX),
 * 0x20 (string temp), 0x38/0x2c, 0x50/0x44, 0x68/0x5c (new UveListOwner x3),
 * 0x0 (close).
 */
#include <time.h>



/* The list anchor: 8 bytes, own no-argument inline ctor.  As a MEMBER of the
 * list object it is constructed through `this = list + 0x14`. */



struct UveFileManager;





extern void *g_app;        /* +0x45AF08 */

/* Timer_SlotInit(): prototype in apidecl.h */
/* UveInput_create(): prototype in apidecl.h */
/* UveFileManager_LoadDat(): prototype in apidecl.h */
/* ThreadLocal_Init(): prototype in apidecl.h */

void __fastcall TForm1::FormActivate(TObject *Sender)
{
  class Form1 *self = (class Form1 *)this;   /* R47 B */
  Screen->Cursor = crNone;                 /* binds @Controls@TScreen@SetCursor$qqri */
  if (!self->uv)
  {
    self->uv = new UveDX(g_ctx, 1, 640, 480, 16);
    Timer_SlotInit(&self->uv->timer90.f0, 0x26);   /* R17 V1 */
    self->uv->f3C = 0;
    self->uv->createSoundSys();
    UveInput_create(self->uv, 1);
    UveFileManager_LoadDat(self->uv->fileMgr, "ChickenInvaders.dat");

    self->f1E4 = new UveListOwner(self->uv);
    self->f1E8 = new UveListOwner(self->uv);
    self->f1EC = new UveListOwner(self->uv);

    ThreadLocal_Init(time(0));
    self->f1F2 = 1;
  }
}

/* ==== intro_play.cpp ==== */
// Intro_Play  0x409990  3826 bytes  - reconstruction from the original stream.
#pragma link "VCL35.LIB"

/* ---------------- class model ---------------- */



class DelaySprite : public Sprite
{
public:
  DelaySprite(void *dx, int x, int y, int chain, int a, int b)
      : Sprite(dx, x, y, chain) { f94 = a; f98 = b; }
  /* FLATCLASS pass 62: implicit dtor */
  /* Shipped VMT 0x450478 slot +0x04 = 0x40E3E0 (0x36 B): a countdown, then the base
   * tick, then `f98` expiring marks the sprite disposed.  This is the override that
   * makes the class's table two slots instead of Sprite's inherited one. */
  virtual void Update()
  {
    if (f94 > 0) { --f94; return; }
    Sprite::Update();
    --f98;
    if (f98 > 0) return;
    disposed = 1;
  }
  int f94;                     // +0x94
  int f98;                     // +0x98   -> size 0x9C
};

/* ROUND 7 (merge lane): the intro slot object IS a Background - the shipped
 * Intro_Play stores vptr 0x4505E8 (Background@3+0xC) at this object's final
 * ctor store (measured rel 0x418 in the shipped row), and Background's inline
 * ctor (viewdecl.h: warpX=-1, warpY=-1, scrollPos=0, shake=0 at +0x14..+0x20)
 * is byte-identical in shape to the old local Slot(a=-1,b=-1,c=0,d=0) over the
 * same UveBase chain.  Layout-clone alias (r5 recipe): keep every store, swap
 * which existing class fills the level; @Slot@3 + @$xt$4Slot die. */
/* DelayText: the one declaration in delaytext.hpp (ctor tlclass.cpp, Update textpopup.cpp) */

class VObj
{
public:
  virtual void __stdcall m00(); virtual void __stdcall m01();
  virtual void __stdcall m02(); virtual void __stdcall m03();
  virtual void __stdcall m04(); virtual void __stdcall m05();
  virtual void __stdcall m06(); virtual void __stdcall m07();
  virtual void __stdcall m08(); virtual void __stdcall m09();
  virtual void __stdcall m10(); virtual void __stdcall m11();
  virtual void __stdcall m12(int, int, int); virtual void __stdcall m13(int);
  virtual void __stdcall m14(); virtual void __stdcall m15();
  virtual void __stdcall m16(); virtual void __stdcall m17();
  virtual void __stdcall m18();
};
struct SndInner { char pad[0x3d]; unsigned char f3d; };
struct Snd
{
  char pad0[0xc];
  SndInner *f0c;               // +0x0C
  char pad1[0x14 - 0x10];
  VObj *f14;                   // +0x14
};



/* ---------------- callees ---------------- */
/* Surface_SetColorKey(): prototype in apidecl.h */
  /* surface_loadbmp.cpp */
/* UveDX_frame(): prototype in apidecl.h */
/* UveDX_wait(): prototype in apidecl.h */
   /* uvedx_playanim.cpp */
/* List_Append(): prototype in apidecl.h */
extern "C" void * __fastcall Sprite_Get(void *set, int idx);



static __inline void stopSnd(Snd *s)
{
  if (s->f0c->f3d)
  {
    if (s->f0c->f3d)
      if (s->f14)
        s->f14->m18();
    if (s->f14)
      s->f14->m13(0);
    if (s->f0c->f3d)
      if (s->f14)
        s->f14->m12(0, 0, 1);
  }
}

static __inline void upd(DXx *d) { d->Tick(); }
#pragma warn -aus
static __inline bool escPressed(const void *v)
{
  return (((const unsigned char *)v)[0x45] & 0x80) && !(((const unsigned char *)v)[0x145] & 0x80);
}

/* ---------------- the function ---------------- */
typedef class Form1 Form1View;   /* R47 B: elaborated alias (global Form1 now shadows the type name) */
void Form1View::Intro_Play()
{
  Background *slot;
  Background *np;
  Surface_SetColorKey((Surface *)dx->surf24, 0, 0);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((UveDX *)dx)->playAnim("gfx/interaction.uan", 0, 0);
  stopSnd(snd260);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/presents.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 2000);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/uveDX.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 2000);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/SStudio.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 2000);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/particleflux.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 2000);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/dolby.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 2000);
  Surface_SetColorKey((Surface *)dx->surf28, 0, 0);
  ((Surface *)dx->surf28)->LoadBMP("gfx/logo.bmp", -32768, -32768);
  UveDX_frame(dx);
  UveDX_wait(dx, 5000);

  np = (slot = new Background(dx));
  List_Append((char *)dx + 0x14, np);
  slot->warpY = 1;

  DelaySprite *earth = new DelaySprite(dx, 320, 240, (int)g_ctx->f248, 0, 0x389);
  List_Append((char *)dx + 0x14, earth);

  LNode *tn;
  tn = new DelayText(dx, 200, "a long time ago", 100, 120), List_Append((char *)dx + 0x14, tn);
  tn = new DelayText(dx, 240, "in a galaxy far away...", 100, 120), List_Append((char *)dx + 0x14, tn);
  tn = new DelayText(dx, 160, "the", 300, 130), List_Append((char *)dx + 0x14, tn);
  tn = new DelayText(dx, 200, "chicken invasion", 300, 130), List_Append((char *)dx + 0x14, tn);
  tn = new DelayText(dx, 240, "begins!", 300, 130), List_Append((char *)dx + 0x14, tn);

  for (int sc = -380; sc <= 0; sc++)
  {
    dx->scroll = sc;
    upd(dx);
    if (escPressed(dx->input))
      return;
  }

  for (int i = 0; i < 200; i++)
  {
    List_Append((char *)dx + 0x14, new IntroChicken(dx));
  }

  for (int i = 0; i < 300; i++)
  {
    upd(dx);
    if (escPressed(dx->input))
      return;
  }

  LNode *tl1, *tl2, *tl3, *tl4;
  tl1 = new DelayText(dx, 200, "meanwhile...", 0, 40), List_Append((char *)dx + 0x14, tl1);
  tl2 = new DelayText(dx, 200, "a couple of light years away", 50, 80), List_Append((char *)dx + 0x14, tl2);
  tl3 = new DelayText(dx, 200, "our hero is faced with", 150, 100), List_Append((char *)dx + 0x14, tl3);
  tl4 = new DelayText(dx, 240, "problems of his own...", 150, 100), List_Append((char *)dx + 0x14, tl4);

  for (int i = 0; i < 230; i++)
  {
    dx->scroll += 2;
    dx->Tick();
    if (escPressed(dx->input))
      return;
  }

  slot->warpY = 4;

  Sprite *chicken = new Sprite(dx, 340, 240, (int)Sprite_Get(spr250, 0));
  List_Append((char *)dx + 0x14, chicken);
  Sprite *fighter = new Sprite(dx, 250, 300, (int)Sprite_Get(spr20c, 4));
  List_Append((char *)dx + 0x14, fighter);

  for (int sc = -480; sc <= 0; sc += 8)
  {
    dx->scroll = sc;
    upd(dx);
    if (escPressed(dx->input))
      return;
  }
  dx->scroll = 0;
  slot->warpY = 0;

  for (int i = 0; i < 50; i++)
  {
    upd(dx);
    if (escPressed(dx->input))
      return;
  }

  DelaySprite *b1 = new DelaySprite(dx, 200, 230, (int)Sprite_Get(spr254, 0), 0, 0x50);
  List_Append((char *)dx + 0x14, b1);
  DelaySprite *b2 = new DelaySprite(dx, 380, 350, (int)Sprite_Get(spr254, 1), 0x64, 0x50);
  List_Append((char *)dx + 0x14, b2);
  DelaySprite *b3 = new DelaySprite(dx, 200, 230, (int)Sprite_Get(spr254, 2), 0xc8, 0x28);
  List_Append((char *)dx + 0x14, b3);

  for (int i = 0; i < 280; i++)
  {
    upd(dx);
    if (escPressed(dx->input))
      return;
  }
}

/* --- 0x40A990..0x40D77F: ProgressBar, PlaySoundAt, Wipe, Paint, Log, Assets, FormClose, Quit, Timer1Timer --- */

/* ==== progressbar.cpp ==== */
/* ProgressBar_Draw @0x40A990 — recovered as exact-shape C++.
 * Only the link addresses of g_ctx and Surface_SetColorKey differ. */
/* Form: assets_loadall.cpp (earlier in unit_main) owns the one @Form@ view */

void Form::drawProgress(int x, int y, int fill, int w, int h)
{
  struct Rect { int left, top, right, bottom; } r;
  r.left = x - 2;
  r.right = r.left + w + 4;
  r.top = y - 2;
  r.bottom = r.top + h + 4;
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, (int *)&r, g_ctx->colorkey1);
  r.left++; r.right--; r.top++; r.bottom--;
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, (int *)&r, 0);
  r.left++; r.right = r.left + fill; r.top++; r.bottom--;
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, (int *)&r, g_ctx->colorkey2);
}

/* ==== sound_playat_member.cpp ==== */
/* Sound_PlayAt @0x40AA38 - 160 B, 62 instructions. EXACT (EQUAL(code)).
 *   ./agent_verify.sh /tmp/r15/smallrows/spa_a '@App@PlaySoundAt$qp8UveSoundi' 0x40AA38 160
 *   -> orig 62 insn / 160 B | ours 62 insn / 160 B, 62/62 equal.
 * Recovered with the DX7 <dsound.h> (DX_SDK.md).  Member function:
 * App::PlaySoundAt(UveSound *snd, int x); the one-line delta from the old near
 * miss is `if ((int)snd->com)` at the SetCurrentPosition guard (playbook 88c).
 *
 * It is a MEMBER function, not a free function:
 *
 *   void App::PlaySoundAt(UveSound *snd, int x)      // this = arg 0 = the app
 *   {
 *     int pan = ((x - (*(UveDX **)((char *)this + 0x1E0))->f54) * 10000 - 3200000) / 1280;   // uve = this+0x1E0
 *     if (snd->owner->flag3d && snd->com) snd->com->SetPan(pan);
 *     if (snd->owner->flag3d)
 *     {
 *       if (snd->owner->flag3d && snd->com) snd->com->Stop();
 *       if ((int)snd->com) snd->com->SetCurrentPosition(0);
 *       if (snd->owner->flag3d && snd->com) snd->com->Play(0, 0, 0);
 *     }
 *   }
 *
 * That is the difference that had blocked nineteen instruction slots: written as
 * a free function BCC32 gives the first parameter the first free scratch
 * register (eax) and pushes `x` to ecx; written as a member it keeps `this` in
 * ecx and gives `x` edx, which is exactly the binary.  With the member form the
 * first 40 of 62 instructions match byte for byte, including the whole pan
 * computation, the idiv, and all three &&-guard blocks.
 *
 * Call site confirmation (0x40258D): `push x; push [app+0x284]; push app;
 * call; add esp,0xc` -- arg0 is the app, `this+0x1E0` is the UveDX, so the
 * method belongs to the app/form class, and `app+0x284` is the UveSound slot.
 *
 * RESIDUE SOLVED (this session): the "park" statement is playbook 88c --
 * `(int)` on the pointer condition.  `if (snd->com)` always compiles to
 * `mov reg,[ebx+0x14] / test reg,reg`, and the cached register is what then
 * forces ecx/edx onto the three following blocks (13 of the 14 missing slots).
 * `if ((int)snd->com)` emits the binary's memory compare
 *
 *   cmp dword [ebx+0x14],0 / je skip / push 0 / mov edx,[ebx+0x14] / push edx
 *
 * and re-loads the pointer for the call's `this`, which is exactly the binary.
 * Only the THIRD guard needs it: the three `flag3d && com` guards already
 * branch on the memory operand.  Measured: casting only #3 -> EQUAL(code)
 * 62/62, 160 B; casting #1/#2/#4 but not #3 -> 53/62, 158 B.
 *
 * Everything else is pinned: the pan is ((x-origin)*10000-3200000)/1280
 * (`shl 4`, four `lea` = x625, `add 0xFFCF2C00`, `cdq`/`idiv 0x500`), giving
 * +-2500 across the 640 px playfield; the four COM slots are DX7
 * IDirectSoundBuffer 0x40 SetPan(pan), 0x48 Stop(), 0x34 SetCurrentPosition(0),
 * 0x30 Play(0,0,0); the Play call is nested inside `if (flag3d)` because both
 * `je` guards jump to the function end.  Borland's COM convention pushes the
 * object pointer as arg 0, which is why the shipping <dsound.h> reproduces the
 * call shapes byte for byte.
 */




void App::PlaySoundAt(Sound *snd, int x)   /* R15 U3: was POD UveSound* */
{
  int pan = ((x - (*(UveDX **)((char *)this + 0x1E0))->f54) * 10000 - 3200000) / 1280;   /* R16 playat2: origin@+0x54 == f54 */
  if (((SoundOwner *)snd->owner)->flag3d && snd->buf)   /* R15 U3: com == buf */
    snd->buf->SetPan(pan);
  if (((SoundOwner *)snd->owner)->flag3d)
  {
    if (((SoundOwner *)snd->owner)->flag3d && snd->buf)
      snd->buf->Stop();
    if ((int)snd->buf)
      snd->buf->SetCurrentPosition(0);
    if (((SoundOwner *)snd->owner)->flag3d && snd->buf)
      snd->buf->Play(0, 0, 0);
  }
}

/* ==== screen_wipe.cpp ==== */
/* Screen_Wipe @0x40AAD8 — 231 B, 85 instructions, instruction-exact.
 *
 * The screen-clear effect between levels: it stamps the primary surface onto the
 * back buffer once, then closes a horizontal band from both edges (top band
 * 0..y, bottom band 480-y..480) as a colour key, presenting a frame per step
 * until the two bands meet.
 *
 *   void Screen_Wipe(App *app)
 *   {
 *     int slot[2];
 *     int y;
 *     RECT rc;
 *     Timer_SlotInit(slot, 0);
 *     Timer_SlotInit(slot, app->dx->f94);     // frame interval
 *     rc = g_fullRect;                        // {0, 0, 640, 480} @0x44D404
 *     y = 0;
 *     SpriteBlt(app->dx->surf24, app->dx->surf28, 0, 0, 0, 0, 1.0);
 *     while (0xf5 - y > 1)                    // y < 244
 *     {
 *       rc.top = 0;             rc.bottom = y;
 *       Surface_SetColorKey(app->dx->surf28, &rc, 0);
 *       rc.top = 0x1e0 - y;     rc.bottom = 0x1e0;
 *       Surface_SetColorKey(app->dx->surf28, &rc, 0);
 *       UveDX_frame(app->dx);
 *       FrameLimiter_Wait(slot);
 *       y = (y + 0xf5) / 2;                   // y = (y + 245) / 2
 *     }
 *   }
 *
 * Three shape details that decide the match:
 *
 *  1. the loop is a `while`, not a do/while: the binary has the entry `jmp` to
 *     the test and the test at the bottom (`jmp test; body; test; jg body`),
 *     which is BCC's while layout. A do/while drops the entry jump.
 *  2. the condition is `0xf5 - y > 1`, not `0xf5 - y - 1 > 0`: BCC rewrites
 *     "x > 1" as `dec x; jg` (no extra `test eax,eax`), which is what the
 *     binary has.
 *  3. `y = 0;` must sit *between* `rc = g_fullRect;` and the SpriteBlt call as
 *     its own statement (declared uninitialized at the top). With
 *     `int y = 0;` at the top the scheduler hoists `xor ebx,ebx` to the
 *     prologue and the two `rep movs` setup instructions move as well — same
 *     instructions, 4 diffs, no match.
 *
 * Register file as recovered: esi = app, ebx = y, edi = &rc, ecx = rep count;
 * frame 0x18 = slot[2] at [ebp-8] + RECT at [ebp-0x18].
 */

/* UveDX comes from viewdecl.h: this TU's private view (primary +0x24, backbuf +0x28,
 * f94 +0x94) is the same object, so the shared header spells them surf24 / surf28 /
 * timer144[1].  One view per type is what lets this TU compile inside the shipped
 * unit (UNIT_LAYOUT.md Update 113). */


/* the full-screen rect at 0x44D404 */
RECT g_fullRect = { 0, 0, 640, 480 };

/* FrameLimiter_Wait(): apidecl.h */
/* SpriteBlt(): prototype in apidecl.h */

void App::wipe()
{
  int slot[2];
  int y;
  RECT rc;

  Timer_SlotInit(slot, 0);
  Timer_SlotInit(slot, dx->timer90.f4);   /* R17 V1 */

  rc = g_fullRect;
  y = 0;

  SpriteBlt(dx->surf24, dx->surf28, 0, 0, 0, 0, 1.0);

  while (0xf5 - y > 1)
  {
    rc.top = 0;
    rc.bottom = y;
    Surface_SetColorKey((Surface *)dx->surf28, &rc, 0);

    rc.top = 0x1e0 - y;
    rc.bottom = 0x1e0;
    Surface_SetColorKey((Surface *)dx->surf28, &rc, 0);

    UveDX_frame(dx);
    FrameLimiter_Wait(slot);

    y = (y + 0xf5) / 2;
  }
}

/* ==== form_paint.cpp ==== */
/* The 68-constant pool prefix that used to live here (0x3AA B) is emitted by
 * real code now: this file is compiled inside unit_main.cpp together with the
 * functions that use those literals, in the shipped pool order.
 */



   /* List::clear, 0x40D84C - standalone TU needs it */
#pragma link "VCL35.LIB"

class GameController;
struct FontX;

/* UveDX comes from viewdecl.h - this TU's private UveDXx view (+0x14 list,
 * +0x28 surf, +0x34 input, +0x58 phase) is the same object, so the shared
 * header's names are used below (list / surf28 / input / scroll). */

void __fastcall TForm1::FormPaint(TObject *Sender)
{
  if (!f1F2)
    return;
  if (f1F1)
    return;
  f1F1 = 1;
  Log_Write(dx, "Entering Form::Paint()");
  Screen->Cursor = crNone;
  if (!f1F0)
  {
    Assets_LoadAll(this);
    f1F0 = 1;
    ((class Form1 *)this)->Intro_Play();
    ((List *)&((UveDX *)dx)->anchor)->clear();
    ((UveDX *)dx)->scroll = 0;
    UveInput_waitRelease(((UveDX *)dx)->input);
    GameController *w = new GameController(dx);
    f298 = w;
    List_Append(&((UveDX *)dx)->anchor, w);
    Messenger *h = new Messenger(dx);
    f29C = h;
    List_Append(&((UveDX *)dx)->anchor, h);
  }
  while (!f2B4)
  {
    ((UveDX *)dx)->Tick();
    Application->ProcessMessages();
  }
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, 0, 0);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 180, "did you know...", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 210, "you can compare yourself against", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 230, "people from all over the world", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 250, "by uploading your high scores", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 270, "to the chicken invaders internet high score tables!", 6);
  UveDX_frame((UveDX *)dx);
  UveDX_wait((UveDX *)dx, 10000);
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, 0, 0);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 180, "the chickens are back and they're taking over the solar system!", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 200, "continue your adventure in", 6);
  ((Surface *)((UveDX *)dx)->surf28)->LoadBMP("gfx/ci2.bmp", -32768, 230);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 270, "the next wave!", 6);
  UveDX_frame((UveDX *)dx);
  UveDX_wait((UveDX *)dx, 10000);
  Surface_SetColorKey((Surface *)((UveDX *)dx)->surf28, 0, 0);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 190, "visit", 6);
  DrawText_Centered(f2A8, ((UveDX *)dx)->surf28, 320, 220, "www.interactionstudios.com", 6);
  DrawText_Centered(f2AC, ((UveDX *)dx)->surf28, 320, 265, "for more information", 6);
  UveDX_frame((UveDX *)dx);
  UveDX_wait((UveDX *)dx, 60000);
  Application->Terminate();
}
/* Log_Write is inline above (emitted here at 0x40B1E0) */

/* ==== assets_loadall.cpp ==== */
// Assets_LoadAll  0x40B248  9062 bytes
#include <new>

#pragma link "VCL35.LIB"

extern "C" double g_cos[256];


/* int probeColorKey(int color) is the Surface member at 0x410410 */



/* (SlimBase deleted in round 8 with the Chain view below - it sized nothing else.) */
/* ROUND 7 (merge lane): the SurfA wrapper vehicle is DELETED.  The shipped
 * Assets_LoadAll sites call @Surface@$bctr$qpv17System@AnsiString (0x40F84C,
 * the file-loading Surface ctor) DIRECTLY (measured: the 4 sites' shipped
 * call targets, instruction streams identical 2610/2610).  Our wrapper
 * comdat duplicated that ctor's first stores and carried its own
 * DC/ECT riders (@_$DCEC$ 32 B + @_$ECTFC$ 44 B, ours-only: the shipped has
 * no SurfA xt).  The 4 sites now `new Surface(...)` (viewdecl.h, already
 * included): same 0x40 @$bnew push, same AnsiString temp, call target masked
 * by the row verifier, and the sites' free-on-throw entries reference the
 * already-placed Surface ctor DC table (@_$DCYB$, via font_ctor's sites). */
/* The three element constructors are NOT local to this unit: they are the real
 * class constructors the shipped image calls from the 41 `new` sites
 *   SurfaceChain::SurfaceChain(void *, AnsiString)  0x41080C  20 sites (scclass.cpp)
 *   Sound::Sound(void *, AnsiString)   0x415D50   14 sites  (sound_ctor.cpp)
 *   SpriteFont::SpriteFont  (void *, AnsiString)   0x416AD0    3 sites  (font_ctor.cpp)
 * Each site is `push this / push dx / push &AnsiString-temp / call ctor`
 * (`add esp,0xC` in the binary), i.e. an ordinary 3-argument cdecl call to the
 * out-of-line constructor - so the only thing this unit needs is the
 * declaration, and the ctor's own body stays in the unit that owns the row.
 * (Declaring them here instead of calling invented `extern "C"` shims also
 * makes this translation unit position-independent in the link: it no longer
 * imports a symbol that nothing defines.)  The pad members below only fix
 * sizeof so the `new` size argument keeps matching the binary. */
/* ROUND 8 (Chain merge): the local SlimBase-based `Chain` view is DELETED -
 * the sites news the real viewdecl SurfaceChain directly (0x1C, (dx,base)
 * ctor declared there, body in scclass.cpp).  The view's `virtual ~Chain()`
 * declaration + empty definition were what emitted @Chain@3 from THIS unit;
 * SlimBase (only used as its base) is deleted with it. */





extern "C" void Surface_LoadFile(void *s, void *dx, const char *name);




extern "C" void Assets_LoadAll(void *self_)
{
#define self ((Form *)self_)
  int n = 0;
  /* --- colour-key probes ------------------------------------------------ */
  self->f2a0 = (void *)(((Surface *)self->dx->surf24))->probeColorKey(0xffdc00);
  self->f2a4 = (void *)(((Surface *)self->dx->surf24))->probeColorKey(0xffffff);

  /* --- step 1 of the progress bar, then the sin/cos tables -------------- */
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  int i = 0;
  struct SV { void *v; } sv1, sv2, sv3, sv4, sv5, sv6, sv7, sv8, sv9, sv10, sv11, sv12, sv13, sv14;
  struct DP { double *p; } dps, dpc;
  dpc.p = g_cos;
  dps.p = g_sin;
  do
  {
    *dps.p = -sin(1.5705 - (double)i * 6.282 * 0.00390625f);
    *dpc.p = cos(1.5705 - (double)i * 6.282 * 0.00390625f);
    i++; dpc.p++, dps.p++;
  } while (i < 0x100);
  /* ---- 41 asset blocks, unrolled, in binary order ---- */
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f1f4 = new Surface(self->dx, "gfx/salmonsky.bmp"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((Surface *)self->f1f4)->setAnchor(0);
  ((Surface *)self->f1f4)->flags = 0;

  self->AddGfx(self->f1f8 = new SurfaceChain(self->dx, "gfx/chickenb"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f1f8)->setScale(0.75);

  self->AddGfx(self->f208 = new SurfaceChain(self->dx, "gfx/chicken-attack"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f208)->setScale(0.75);

  self->AddGfx(self->f20c = new SurfaceChain(self->dx, "gfx/fighter"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f20c)->setScale(0.5);

  self->AddGfx(self->f210 = new SurfaceChain(self->dx, "gfx/sparc"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f214 = new SurfaceChain(self->dx, "gfx/crystal"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f214)->setScale(0.25);

  self->AddGfx(self->f218 = new SurfaceChain(self->dx, "gfx/smoke"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f21c = new SurfaceChain(self->dx, "gfx/missile"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f220 = new SurfaceChain(self->dx, "gfx/exhaust"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f220)->setAnchorAll(8);

  self->AddGfx(self->f224 = new SurfaceChain(self->dx, "gfx/shield"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f228 = new SurfaceChain(self->dx, "gfx/egg"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f228)->relink(1, 1, -1);

  self->AddGfx(self->f22c = new SurfaceChain(self->dx, "gfx/chickenleg"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f230 = new SurfaceChain(self->dx, "gfx/giftbox"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f230)->relink(2, 0, -1);

  self->AddGfx(self->f234 = new SurfaceChain(self->dx, "gfx/asteroid-big-rock"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f234)->relink(2, 0, -1);

  self->AddGfx(self->f238 = new SurfaceChain(self->dx, "gfx/asteroid-small-rock"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f238)->relink(2, 0, -1);

  self->AddGfx(self->f23c = new SurfaceChain(self->dx, "gfx/asteroid-big-fire"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f23c)->relink(2, 0, -1);

  self->AddGfx(self->f240 = new SurfaceChain(self->dx, "gfx/asteroid-small-fire"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f240)->relink(2, 0, -1);

  self->AddGfx(self->f244 = new SurfaceChain(self->dx, "gfx/feather"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f248 = new Surface(self->dx, "gfx/earth_0.bmp"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f24c = new Surface(self->dx, "gfx/heart.bmp"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f250 = new SurfaceChain(self->dx, "gfx/burger"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f250)->relink(2, 0, -1);
  *(int *)((char *)Sprite_Get(self->f250, 0) + 0x28) = 10;   /* int at +0x28 (sprite.hpp spells it double scale) */
  *(int *)((char *)Sprite_Get(self->f250, 1) + 0x28) = 10;

  self->AddGfx(self->f254 = new SurfaceChain(self->dx, "gfx/talkbubble"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f258 = new Surface(self->dx, "gfx/logo-small_0.bmp"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddGfx(self->f25c = new SurfaceChain(self->dx, "gfx/chicken-boss"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SurfaceChain *)self->f25c)->setScale(0.75);

  self->AddSfx(self->f260 = new Sound(self->dx, "sfx/2001.wav"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddSfx(self->f264 = new Sound(self->dx, "sfx/space.wav"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  self->AddSfx(self->f268 = new Sound(self->dx, "sfx/bonewah.wav"));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv1.v = (self->f26c = new Sound(self->dx, "sfx/fanfar1.wav")), sv1.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv2.v = (self->f270 = new Sound(self->dx, "sfx/fx11.wav")), sv2.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv3.v = (self->f274 = new Sound(self->dx, "sfx/fx110.wav")), sv3.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv4.v = (self->f278 = new Sound(self->dx, "sfx/rdfx31.wav")), sv4.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv5.v = (self->f27c = new Sound(self->dx, "sfx/rdfx31-boss.wav")), sv5.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv6.v = (self->f280 = new Sound(self->dx, "sfx/tr3_239.wav")), sv6.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv7.v = (self->f284 = new Sound(self->dx, "sfx/cannonfire.wav")), sv7.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv8.v = (self->f288 = new Sound(self->dx, "sfx/fx113.wav")), sv8.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv9.v = (self->f28c = new Sound(self->dx, "sfx/chomp.wav")), sv9.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv10.v = (self->f290 = new Sound(self->dx, "sfx/gpolice_12.wav")), sv10.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1ec + 0x14, (sv11.v = (self->f294 = new Sound(self->dx, "sfx/harley1.wav")), sv11.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1e4 + 0x14, (sv12.v = (self->f2a8 = new SpriteFont(self->dx, "gfx/alphabet")), sv12.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  List_Append((char *)self->f1e4 + 0x14, (sv13.v = (self->f2ac = new SpriteFont(self->dx, "gfx/alphabet-s")), sv13.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);
  ((SpriteFont *)self->f2ac)->spaceW = 6;

  List_Append((char *)self->f1e4 + 0x14, (sv14.v = (self->f2b0 = new SpriteFont(self->dx, "gfx/font3x7")), sv14.v));
  ++n;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  /* --- tail: one more step, then a filler loop to 50 -------------------- */
  ++n;
  ((SpriteFont *)(char *)self->f2b0)->spaceW = 2;
  Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
  ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
  UveDX_frame(self->dx);

  while (n < 0x32)
  {
    ++n;
    Surface_SetColorKey((Surface *)self->dx->surf28, 0, 0);
    ((Form *)self)->drawProgress(218, 230, n * 4, 200, 20);
    UveDX_frame(self->dx);
  }
}

#undef self
void __fastcall TForm1::FormClose(TObject *Sender)
{
  (void)Sender;
}

/* ==== quit_confirm.cpp ==== */


/* UveInput: uveinput.hpp (via viewdecl chain? no - include it) */

static inline bool Pressed(unsigned char v) { return (v & 0x80) != 0; }

extern "C" bool Quit_Confirm(AppCtx *app);
bool Quit_Confirm(AppCtx *app)
{
  ((App *)app)->wipe();
  Surface_SetColorKey((Surface *)((UveDX *)app->dx)->surf28, 0, 0);
  DrawText_Centered(g_ctx->fontBig, ((UveDX *)app->dx)->surf28, 320, 235,
                    "press esc to go back or any other key to quit", 6);
  UveDX_frame((UveDX *)app->dx);
  UveInput_waitRelease(((UveDX *)app->dx)->input);
  ((UveInput *)((UveDX *)app->dx)->input)->waitPress();
  return !Pressed(((UveInput *)((UveDX *)app->dx)->input)->keys[1]);
}

/* ==== timer.cpp ==== */
void __fastcall TForm1::Timer1Timer(TObject *Sender)
{
  (void)Sender;
  ((UveBase *)this->dx)->Update();
}

/* Exact dlist<T> template method bodies in reverse order for BCC32 LIFO emission */
template<class T> void dlist<T>::clear()
{
  while (head)
  {
    T *node = head;
    head = node->next;
    delete node;
  }
}

template<class T> int dlist<T>::count()
{
  T *p = head;
  int n = 0;
  while (p != 0)
  {
    n++;
    p = p->next;
  }
  return n;
}

template<class T> void dlist<T>::remove(T *N)
{
  if (N == head)
  {
    if (head->next)
    {
      head = head->next;
      head->prev = 0;
    }
    else
    {
      head = tail = 0;
      return;
    }
  }
  else if (N == tail)
  {
    tail = tail->prev;
    tail->next = 0;
    return;
  }
  else
  {
    N->prev->next = N->next;
    N->next->prev = N->prev;
  }
  return;
}

template<class T> void *dlist<T>::insert(T *NN, T *E)
{
  NN->next = E->next;
  NN->prev = E;
  E->next = NN;
  NN->next->prev = NN;
  if (E == tail) tail = NN;
  return NN;
}

template<class T> void *dlist<T>::add(T *N)
{
  if (!head)
  {
    head = tail = N;
    N->next = 0;
    N->prev = 0;
  }
  else
  {
    tail->next = N;
    N->prev = tail;
    N->next = 0;
    tail = N;
    return this;
  }
}

template<class T> dlist<T>::~dlist()
{
  clear();
}

/* --- 0x40D780..0x40E3E0: dlist helpers + DelaySprite::Update --- */

#pragma option pop
