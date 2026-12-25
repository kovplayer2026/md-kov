#include <genesis.h>

#ifndef SPR_SIZE
#define SPR_SIZE(hs, vs) ((((hs) - 1) << 2) | ((vs) - 1))
#endif

#define SCREEN_W      256
#define GROUND_Y      176
#define ENT_MAX       32
#define FX_MAX        12
#define CHAIN_LEN     4
#define NCHAR         8
#define LV_WIDTH      2048
#define SPR_TILE_BASE 1200
#define FX_TILE_BASE  1300
#define SP16          SPR_SIZE(2, 2)

/* ================= 运行时图块 ================= */
static u8 frameBuf[128];

static void tile_set(u8* t, int x, int y, u8 c)
{
    u8* p = &t[y * 4 + (x >> 1)];
    if (x & 1) *p = (u8)((*p & 0xF0) | (c & 0x0F));
    else       *p = (u8)((*p & 0x0F) | ((u8)(c & 0x0F) << 4));
}

static void build_char_frame(u8 body, u8 head, u8 edge)
{
    for (int i = 0; i < 128; i++) frameBuf[i] = 0;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            int on = (x >= 4 && x <= 11 && y >= 3 && y <= 14);
            int hd = (x >= 5 && x <= 10 && y >= 2 && y <= 6);
            if (!on && !hd) continue;
            u8 c = body;
            if (hd) c = head;
            if (x == 4 || x == 11 || y == 14) c = edge;
            int t = (y >= 8 ? 2 : 0) + (x >= 8 ? 1 : 0);
            tile_set(&frameBuf[t * 32], x & 7, y & 7, c);
        }
    }
}

static void build_fx_frame(u8 col)
{
    for (int i = 0; i < 128; i++) frameBuf[i] = 0;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            int d = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if (d < 20 || (x > 6 && x < 10) || (y > 6 && y < 10)) {
                int t = (y >= 8 ? 2 : 0) + (x >= 8 ? 1 : 0);
                tile_set(&frameBuf[t * 32], x & 7, y & 7, col);
            }
        }
    }
}

static void build_bg_tile(u8* t, u8 col, u8 edge)
{
    for (int i = 0; i < 32; i++) t[i] = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            tile_set(t, x, y, (x == 0 || y == 0) ? edge : col);
}

/* ================= 调色板 ================= */
#define PAL16 0x0000,0x0222,0x0444,0x0888,0x0EEE,0x0EEC,0x0C62,0x0820, \
              0x000E,0x00AE,0x0EE0,0x00E0,0x0E00,0x0A00,0x0AAA,0x0FFF
static const u16 paletteAll[64] = { PAL16, PAL16, PAL16, PAL16 };


/* ================= 招式数据 ================= */
typedef struct { u8 t, hs, he, cs, ce; s8 vx; u8 dmg, w, h, ox, oy; } Move;

#define MV(t,hs,he,cs,ce,vx,dmg,w,h,ox,oy) { t,hs,he,cs,ce,vx,dmg,w,h,ox,oy }

static const Move ch[NCHAR][CHAIN_LEN] = {
    { MV( 9,3,5,6,8,1, 8,24,16,12,8), MV(10,3,6,7,9,1, 9,28,16,14,6),
      MV(11,4,7,8,10,0,11,26,20,12,2), MV(14,5,9,0,0,3,18,34,22,16,4) },
    { MV(10,4,6,7,9,0,10,26,16,12,8), MV(12,5,8,9,11,1,12,30,18,14,6),
      MV(12,5,8,9,11,0,13,26,22,12,2), MV(16,7,11,0,0,2,21,36,24,16,4) },
    { MV( 8,2,4,5,7,1, 7,22,14,10,8), MV( 8,3,5,6,8,1, 8,24,14,12,6),
      MV( 9,3,6,7,9,0, 9,20,20,10,2), MV(12,4,8,0,0,2,15,30,20,14,4) },
    { MV( 8,2,4,5,7,2, 7,22,14,10,8), MV( 8,3,5,6,8,2, 8,24,14,12,6),
      MV(10,4,7,8,10,1,10,22,18,10,2), MV(13,5,9,0,0,4,17,32,20,14,4) },
    { MV( 9,3,5,6,8,0, 7,20,14,10,8), MV(11,4,7,8,10,0, 9,46,12,10,6),
      MV(11,4,7,8,10,0, 9,46,12,10,6), MV(15,6,10,0,0,0,16,50,12,10,4) },
    { MV(10,4,6,7,9,0, 8,22,16,10,8), MV(11,4,7,8,10,0,10,40,20,10,6),
      MV(12,5,8,9,11,0,12,30,28,10,2), MV(16,7,11,0,0,0,19,36,30,10,4) },
    { MV( 7,2,4,5,6,2, 6,20,14,10,8), MV( 7,2,4,5,7,2, 7,22,14,12,6),
      MV( 9,3,6,7,9,0, 9,20,20,10,2), MV(12,4,8,0,0,3,15,30,20,14,4) },
    { MV(12,5,8,9,11,0,12,28,18,12,8), MV(14,6,10,11,13,0,14,26,24,12,6),
      MV(14,6,10,11,13,0,15,30,24,12,2), MV(18,8,12,0,0,2,24,40,26,16,4) }
};

static const Move sp[NCHAR][3] = {
    { MV(22,6,12,0,0,2,26,48,24,20,0), MV(26,8,16,0,0,4,30,40,28,18,0), MV(30,10,18,0,0,0,34,32,40,16,-8) },
    { MV(24,7,14,0,0,5,28,44,22,18,2), MV(20,4, 9,0,0,0, 0, 0, 0, 0, 0), MV(32,11,20,0,0,0,36,30,46,14,-8) },
    { MV(20,5,11,0,0,4,24,46,20,18,0), MV(24,7,14,0,0,3,28,38,26,16,0), MV(28, 9,17,0,0,0,32,30,38,14,-8) },
    { MV(18,4, 9,0,0,6,24,40,20,16,2), MV(24,7,14,0,0,5,28,40,26,18,0), MV(30,10,18,0,0,0,34,34,40,16,-8) },
    { MV(20,5,10,0,0,0,22,96,10,10,6), MV(30,8,22,0,0,0,30,64,96, 0,-8), MV(26, 8,15,0,0,0,28,80,12,10,4) },
    { MV(22,6,12,0,0,0,26,64,20,10,8), MV(32,10,24,0,0,0,32,96,40,10,0), MV(30,10,18,0,0,0,38,48,60,10,-8) },
    { MV(18,4, 9,0,0,5,22,44,20,16,2), MV(26,6,14,0,0,2,27,42,30,16,0), MV(28, 9,17,0,0,0,33,34,38,14,-8) },
    { MV(26,8,16,0,0,3,32,48,26,18,0), MV(22,2, 6,0,0,0, 0, 0, 0, 0, 0), MV(34,12,22,0,0,0,40,36,50,14,-8) }
};

static const u8 c_hp[NCHAR]  = {120,130,110,110,100, 90,100,140};
static const u8 c_atk[NCHAR] = { 14, 15, 12, 12, 11, 13, 11, 16};
static const u8 c_spd[NCHAR] = {  2,  2,  3,  3,  2,  2,  3,  1};
static const u8 c_wgt[NCHAR] = { 12, 14, 10, 10,  9,  8,  9, 16};

/* ================= 实体 ================= */
typedef struct {
    u8  act, team, state, cid, face, step, busy;
    s16 x, y, vx, vy;
    u16 hp, hpMax, tmr, af, atmr, inv, stun, od, life, meter, cooldown;
    u32 mask;
} Ent;

enum { ES_IDLE, ES_WALK, ES_ATTACK, ES_HIT, ES_AIR, ES_OD };

static Ent ents[ENT_MAX];
static s16 camX;
static u16 hitstop;
static u8  playerChar = 0;
static u8  tokenCount = 0;
static u16 itemWine = 1;

static u16 charTileBase(u8 cid) { return (u16)(SPR_TILE_BASE + cid * 8); }

static Ent* ent_player(void)
{
    for (u16 i = 0; i < ENT_MAX; i++)
        if (ents[i].act && ents[i].team == 0) return &ents[i];
    return NULL;
}

static Ent* ent_alloc(u8 team, u8 cid, s16 x, s16 y)
{
    for (u16 i = 0; i < ENT_MAX; i++) {
        if (ents[i].act) continue;
        Ent* e = &ents[i];
        e->act = 1; e->team = team; e->cid = cid; e->face = 0;
        e->x = x; e->y = y; e->vx = e->vy = 0;
        e->hpMax = c_hp[cid]; e->hp = e->hpMax;
        e->state = ES_IDLE; e->step = 0; e->busy = 0;
        e->tmr = 0; e->af = 0; e->atmr = 0;
        e->inv = 0; e->stun = 0; e->od = 0; e->life = 0; e->meter = 0;
        e->mask = 0; e->cooldown = 30;
        return e;
    }
    return NULL;
}

static void ent_free(Ent* e) { if (e) e->act = 0; }

/* ================= 特效 ================= */
typedef struct { u8 act, f, life; s16 x, y; } Fx;
static Fx fxs[FX_MAX];

static void fx_spawn(s16 x, s16 y)
{
    for (u16 i = 0; i < FX_MAX; i++) {
        if (fxs[i].act) continue;
        fxs[i].act = 1; fxs[i].f = 0; fxs[i].life = 8;
        fxs[i].x = x; fxs[i].y = y;
        return;
    }
}

/* ================= 输入 ================= */
#define IB_UP 1
#define IB_DOWN 2
#define IB_LEFT 4
#define IB_RIGHT 8
#define IB_A 16
#define IB_B 32
#define IB_C 64
#define IB_X 128
#define IB_Y 256
#define IB_Z 512
#define IB_START 1024

static u16 inHold, inPress;

static void input_update(void)
{
    static u16 prev;
    u16 raw = JOY_readJoypad(JOY_1);
    u16 b = 0;
    if (raw & BUTTON_UP)    b |= IB_UP;
    if (raw & BUTTON_DOWN)  b |= IB_DOWN;
    if (raw & BUTTON_LEFT)  b |= IB_LEFT;
    if (raw & BUTTON_RIGHT) b |= IB_RIGHT;
    if (raw & BUTTON_A)     b |= IB_A;
    if (raw & BUTTON_B)     b |= IB_B;
    if (raw & BUTTON_C)     b |= IB_C;
    if (raw & BUTTON_X)     b |= IB_X;
    if (raw & BUTTON_Y)     b |= IB_Y;
    if (raw & BUTTON_Z)     b |= IB_Z;
    if (raw & BUTTON_START) b |= IB_START;
    inHold = b;
    inPress = (u16)(b & (u16)~prev);
    prev = b;
}

/* ================= 战斗 ================= */
static void hit_one(Ent* a, const Move* m, u16 flag)
{
    (void)flag;
    s16 ax = a->face ? (s16)(a->x - m->ox - m->w) : (s16)(a->x + m->ox);
    s16 ay = (s16)(a->y + m->oy);

    for (u16 i = 0; i < ENT_MAX; i++) {
        Ent* t = &ents[i];
        if (!t->act || t == a || t->team == a->team) continue;
        if (t->inv) continue;
        if (a->mask & (1uL << i)) continue;
        if (t->state == ES_HIT) continue;

        if (ax + m->w > t->x && ax < t->x + 16 &&
            ay + m->h > t->y && ay < t->y + 24) {
            a->mask |= (1uL << i);
            u16 dmg = m->dmg;
            if (a->od) dmg = (u16)((dmg * 13) / 10);
            if (dmg == 0) continue;
            t->hp = (t->hp > dmg) ? (u16)(t->hp - dmg) : 0;
            t->state = ES_HIT; t->tmr = 0;
            t->stun = (u16)((12 * c_wgt[t->cid]) / 10);
            t->vx = a->face ? -2 : 2;
            t->step = 0; t->busy = 0; t->inv = 6;
            fx_spawn((s16)(t->x + 8), (s16)(t->y + 8));
            hitstop = 3;
            if (a->team == 0) { a->meter += 8; if (a->meter > 300) a->meter = 300; }
        }
    }
}

static const Move* cur_move(Ent* e)
{
    if (e->step < CHAIN_LEN) return &ch[e->cid][e->step];
    return &sp[e->cid][e->step - CHAIN_LEN];
}

static void start_chain(Ent* e, u8 s)
{
    e->state = ES_ATTACK; e->step = s; e->tmr = 0; e->busy = 1; e->mask = 0;
    e->vx = (s16)(e->face ? -(s16)ch[e->cid][s].vx : ch[e->cid][s].vx);
}

static void start_special(Ent* e, u8 i)
{
    e->state = ES_ATTACK; e->step = (u8)(CHAIN_LEN + i); e->tmr = 0;
    e->busy = 1; e->mask = 0;
    e->vx = (s16)(e->face ? -(s16)sp[e->cid][i].vx : sp[e->cid][i].vx);
}

static void anim_step(Ent* e)
{
    if (++e->atmr >= 6) { e->atmr = 0; e->af ^= 1; }
}

/* ================= 关卡 ================= */
static u8 mapTile[LV_WIDTH / 8 * 28];
static s16 windX;
static u16 colsTotal = LV_WIDTH / 8;

static void level_gen(void)
{
    for (u16 r = 0; r < 28; r++) {
        for (u16 c = 0; c < colsTotal; c++) {
            u8 t;
            if (r < 14)      t = (u8)(((c / 16) + (r / 4)) & 1);
            else if (r < 19) t = (u8)(2 + ((c + r) & 1));
            else if (r < 24) t = (u8)(4 + ((c / 4) & 1));
            else             t = 6;
            if (c % 24 == 0 && r >= 18 && r < 24) t = 7;
            mapTile[r * colsTotal + c] = t;
        }
    }
}

static void upload_col(u16 p)
{
    s16 lcol = (s16)((windX / 8) + (s16)p);
    for (u16 r = 0; r < 28; r++) {
        u16 idx = (lcol < 0 || lcol >= (s16)colsTotal)
                    ? 0 : mapTile[r * colsTotal + (u16)lcol];
        VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, idx), p, r);
    }
}

static void camera_follow(Ent* p)
{
    s16 target = (s16)(p->x - 120);
    if (target < 0) target = 0;
    if (target > LV_WIDTH - SCREEN_W) target = LV_WIDTH - SCREEN_W;

    camX += (s16)((target - camX) >> 2);
    if (camX < 0) camX = 0;
    if (camX > LV_WIDTH - SCREEN_W) camX = LV_WIDTH - SCREEN_W;

    while ((camX - windX) > 256 && (windX + 512) < LV_WIDTH) { windX += 8; upload_col(63); }
    while ((camX - windX) < 0 && windX > 0) { windX -= 8; upload_col(0); }

    VDP_setHorizontalScroll(BG_A, (s16)(-(camX - windX)));
    VDP_setHorizontalScroll(BG_B, (s16)(-((camX * 5) >> 3)));
}

/* ================= 敌人 ================= */
static u8 stageId;
static u16 stageTimer;

static void spawn_wave(u16 n)
{
    u8 cid = (u8)(stageId & 1);
    for (u16 i = 0; i < n; i++) {
        s16 x = (rand() & 1) ? (s16)(camX + SCREEN_W + 24) : (s16)(camX - 24);
        if (x < 0) x = 0;
        if (x > LV_WIDTH - 16) x = LV_WIDTH - 16;
        Ent* e = ent_alloc(1, cid, x, GROUND_Y);
        if (e) e->cooldown = 20;
    }
}

static u16 alive_enemies(void)
{
    u16 n = 0;
    for (u16 i = 0; i < ENT_MAX; i++)
        if (ents[i].act && ents[i].team == 1) n++;
    return n;
}

static void enemy_think(Ent* e, Ent* p)
{
    s16 dx = p->x - e->x;
    s16 d = (dx < 0) ? -dx : dx;
    e->face = (dx < 0) ? 1 : 0;

    if (e->cooldown) e->cooldown--;

    if (d < 34) {
        if (e->cooldown == 0) start_chain(e, 0);
        else e->state = ES_IDLE;
    } else if (d < 200) {
        e->state = ES_WALK;
    } else {
        e->state = ES_IDLE;
    }
}

/* ================= 更新 ================= */
static void update_player(Ent* e)
{
    if (e->od) e->od--;

    if (e->state == ES_HIT) {
        e->x += e->vx; e->vx += (e->vx > 0) ? -1 : (e->vx < 0 ? 1 : 0);
        if (++e->tmr >= e->stun) { e->state = ES_IDLE; e->tmr = 0; }
        anim_step(e); return;
    }
    if (e->state == ES_OD) {
        if (++e->tmr >= 30) { e->state = ES_IDLE; e->tmr = 0; }
        anim_step(e); return;
    }
    if (e->state == ES_ATTACK) {
        const Move* m = cur_move(e);
        e->tmr++;
        e->x += e->vx;
        if (e->vx > 0) e->vx--;
        if (e->tmr >= m->hs && e->tmr <= m->he) hit_one(e, m, e->od);

        if (e->step < CHAIN_LEN - 1 && e->tmr >= m->cs && e->tmr <= m->ce &&
            (inPress & IB_A)) { start_chain(e, (u8)(e->step + 1)); anim_step(e); return; }

        if (e->step < CHAIN_LEN) {
            if (inPress & IB_X) { start_special(e, 0); anim_step(e); return; }
            if (inPress & IB_Y) { start_special(e, 1); anim_step(e); return; }
            if (inPress & IB_Z) { start_special(e, 2); anim_step(e); return; }
            if ((inPress & IB_C) && !e->od && e->meter >= 100) {
                e->meter -= 100; e->state = ES_OD; e->tmr = 0;
                e->od = 240; e->step = 0; e->busy = 0; e->mask = 0;
                anim_step(e); return;
            }
        }
        if (e->tmr >= m->t) { e->state = ES_IDLE; e->busy = 0; e->step = 0; e->tmr = 0; }
        anim_step(e); return;
    }

    s16 dx = 0;
    if (inHold & IB_LEFT)  { dx = -(s16)c_spd[e->cid]; e->face = 1; }
    if (inHold & IB_RIGHT) { dx =  (s16)c_spd[e->cid]; e->face = 0; }

    s16 nx = (s16)(e->x + dx);
    if (nx < 0) nx = 0;
    if (nx > LV_WIDTH - 16) nx = LV_WIDTH - 16;
    e->x = nx;
    e->state = dx ? ES_WALK : ES_IDLE;

    if (inPress & IB_B) { e->state = ES_AIR; e->vy = -6; }
    else if (inPress & IB_A) start_chain(e, 0);
    else if (inPress & IB_C) {
        if (inHold & IB_UP) {
            if (itemWine) { itemWine--; e->hp += 40; if (e->hp > e->hpMax) e->hp = e->hpMax; }
        } else if (tokenCount) {
            tokenCount--;
            ent_alloc(2, (u8)(rand() % NCHAR), (s16)(e->x + 24), GROUND_Y);
        }
    }
    anim_step(e);
}

static void update_enemy(Ent* e, Ent* p)
{
    static u16 tick;

    if (e->state == ES_HIT) {
        e->x += e->vx; e->vx += (e->vx > 0) ? -1 : (e->vx < 0 ? 1 : 0);
        if (++e->tmr >= e->stun) { e->state = ES_IDLE; e->tmr = 0; }
        anim_step(e); return;
    }

    if (e->tmr == 0 && !(tick & 7)) enemy_think(e, p);

    if (e->state == ES_WALK) {
        e->x += e->face ? -(s16)c_spd[e->cid] : (s16)c_spd[e->cid];
        if (e->x < 0) e->x = 0;
        if (e->x > LV_WIDTH - 16) e->x = LV_WIDTH - 16;
    }
    if (e->state == ES_ATTACK) {
        const Move* m = &ch[e->cid][0];
        e->tmr++;
        if (e->tmr >= m->hs && e->tmr <= m->he) hit_one(e, m, 0);
        if (e->tmr >= m->t) { e->state = ES_IDLE; e->tmr = 0; e->busy = 0; e->cooldown = 40; }
    }

    tick++;
    anim_step(e);
}

static void update_summon(Ent* e)
{
    if (e->life == 0) { ent_free(e); return; }
    e->life--;

    Ent* tgt = NULL;
    s16 best = 0x7FFF;
    for (u16 i = 0; i < ENT_MAX; i++) {
        Ent* o = &ents[i];
        if (!o->act || o->team != 1) continue;
        s16 d = (s16)(o->x - e->x); if (d < 0) d = -d;
        if (d < best) { best = d; tgt = o; }
    }
    if (tgt) update_enemy(e, tgt);
}

/* ================= 渲染 ================= */
static void render_sat(void)
{
    u16 slot = 0;

    for (u16 i = 0; i < ENT_MAX && slot < 64; i++) {
        Ent* e = &ents[i];
        if (!e->act) continue;
        u16 tile = (u16)(charTileBase(e->cid) + e->af * 4);
        VDP_setSpriteFull(slot, (s16)(e->x - camX), e->y, SP16,
                          TILE_ATTR_FULL(e->team == 1 ? PAL3 : PAL2, FALSE, FALSE, e->face, tile),
                          (u8)((slot + 1) & 63));
        slot++;
    }
    for (u16 i = 0; i < FX_MAX && slot < 64; i++) {
        if (!fxs[i].act) continue;
        VDP_setSpriteFull(slot, (s16)(fxs[i].x - camX), fxs[i].y, SP16,
                          TILE_ATTR_FULL(PAL3, FALSE, FALSE, FALSE,
                                         (u16)(FX_TILE_BASE + fxs[i].f * 4)),
                          (u8)((slot + 1) & 63));
        slot++;
    }
    for (u16 i = slot; i < 64; i++)
        VDP_setSpriteFull(i, 0, -32, SP16,
                          TILE_ATTR_FULL(PAL3, FALSE, FALSE, FALSE, SPR_TILE_BASE),
                          (u8)((i + 1) & 63));

    VDP_updateSprites(64, DMA_QUEUE);
}

static void load_stage(u8 id)
{
    stageId = id;
    stageTimer = 0;

    for (u16 i = 0; i < ENT_MAX; i++)
        if (ents[i].act && ents[i].team != 0) ent_free(&ents[i]);

    Ent* p = ent_player();
    if (p) { p->x = 64; p->y = GROUND_Y; p->hp = p->hpMax; p->state = ES_IDLE; p->vx = p->vy = 0; }
    else   ent_alloc(0, playerChar, 64, GROUND_Y);

    spawn_wave((u16)(3 + (id & 1)));
    if (id == 1) tokenCount++;
}

int main(u16 hardreset)
{
    (void)hardreset;

    VDP_setScreenWidth256();
    VDP_setScreenHeight224();
          PAL_setPalette(4, paletteAll, DMA);

 

    JOY_init();

    for (u16 i = 0; i < 8; i++) {
        build_bg_tile(frameBuf, (u8)(4 + (i & 3)), 3);
        VDP_loadTileData((u32*)frameBuf, i, 1, DMA);
    }

    for (u8 c = 0; c < NCHAR; c++) {
        for (u8 f = 0; f < 2; f++) {
            build_char_frame((u8)(8 + (c % 6)), (u8)(4 + ((c + f) & 1)), 15);
            VDP_loadTileData((u32*)frameBuf,
                             (u16)(SPR_TILE_BASE + c * 8 + f * 4), 4, DMA);
        }
    }

    for (u8 f = 0; f < 2; f++) {
        build_fx_frame(f ? 11 : 5);
        VDP_loadTileData((u32*)frameBuf, (u16)(FX_TILE_BASE + f * 4), 4, DMA);
    }

    level_gen();
    for (u16 c = 0; c < 64; c++) upload_col(c);

    for (u16 y = 0; y < 8; y++)
        for (u16 x = 0; x < 64; x++)
            VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(PAL1, FALSE, FALSE, FALSE, 3), x, y);

    ent_alloc(0, playerChar, 64, GROUND_Y);
    load_stage(0);

    while (TRUE)
    {
        input_update();

        if (inPress & IB_START) {
            playerChar = (u8)((playerChar + 1) % NCHAR);
            Ent* p = ent_player();
            if (p) p->cid = playerChar;
        }

        if (hitstop) {
            hitstop--;
        } else {
            Ent* p = ent_player();
            for (u16 i = 0; i < ENT_MAX; i++) {
                Ent* e = &ents[i];
                if (!e->act) continue;
                if (e->team == 0)      update_player(e);
                else if (e->team == 1) { if (p) update_enemy(e, p); }
                else                   update_summon(e);

                if (e->act && e->state == ES_AIR) {
                    e->vy += 1; e->y += e->vy;
                    if (e->y >= GROUND_Y) { e->y = GROUND_Y; e->vy = 0; e->state = ES_IDLE; }
                }
                if (e->inv) e->inv--;
            }

            for (u16 i = 0; i < FX_MAX; i++) {
                if (!fxs[i].act) continue;
                if (--fxs[i].life == 0) fxs[i].act = 0;
                else fxs[i].f = (u8)(((8 - fxs[i].life) >> 2) & 1);
            }

            if (p) camera_follow(p);

            if (alive_enemies() == 0 && ++stageTimer > 60)
                load_stage((u8)((stageId + 1) % 5));
        }

        render_sat();
        SYS_doVBlankProcess();
    }

    return 0;
}
