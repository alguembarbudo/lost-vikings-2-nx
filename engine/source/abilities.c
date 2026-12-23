/*
 * Habilidades dos vikings - The Lost Vikings 2 NX
 * Veja abilities.h para a evidencia (textos do jogo) de cada regra.
 */
#include <string.h>

#include "abilities.h"

/* Valores de movimento/pulo herdados do motor. Alcances e impulso do gas sao
 * PROTOTIPO: o texto do jogo descreve o efeito, nao os numeros. */
static const VikingStats STATS[VIKING_COUNT] = {
    /* jump  speed  turbo  sword  arm  gas */
    {   12,     3,     6,     0,   0,   0 }, /* Erik: pula e turbo */
    {    0,     3,     3,    28,  64,   0 }, /* Baelog: espada e braco bionico */
    {    0,     3,     3,     0,   0,   8 }, /* Olaf: escudo e gas */
};

const VikingStats *viking_stats(int viking)
{
    if (viking < 0 || viking >= VIKING_COUNT)
        viking = 0;
    return &STATS[viking];
}

int viking_action(int viking)
{
    if (viking == VIKING_ERIK)
        return ACT_JUMP;
    if (viking == VIKING_BAELOG)
        return ACT_SWORD;
    return ACT_SHIELD;
}

void ability_reset(AbilityState *a, int viking)
{
    memset(a, 0, sizeof(*a));
    a->viking = viking;
    a->gas_ready = 1;
}

void ability_tick(AbilityState *a)
{
    if (a->turbo > 0)
        a->turbo--;
    a->arm = 0;
}

void ability_hold(AbilityState *a, int shield, int duck)
{
    a->shield = shield ? 1 : 0;
    a->duck = duck ? 1 : 0;
}

void ability_grounded(AbilityState *a)
{
    a->air_jump = 0;
    a->gas_ready = 1;
}

int ability_jump(AbilityState *a, int on_ground)
{
    const VikingStats *s = viking_stats(a->viking);

    if (a->viking != VIKING_ERIK)
        return 0;
    if (on_ground) {
        a->air_jump = 0;
        return s->jump_power;
    }
    if (!a->air_jump) { /* [016]/[022]: B no auge do pulo usa o turbo */
        a->air_jump = 1;
        a->turbo = 20;
        return s->jump_power / 2 + 4;
    }
    return 0;
}

int ability_special(AbilityState *a, int on_ground, int falling)
{
    const VikingStats *s = viking_stats(a->viking);

    if (a->viking == VIKING_ERIK) {
        a->turbo = 24; /* [018]: Y correndo da velocidade para quebrar paredes */
        return 0;
    }
    if (a->viking == VIKING_BAELOG) {
        a->arm = 1; /* [012]/[024]: braco bionico */
        return 0;
    }
    if (!on_ground && falling && a->gas_ready) { /* [034]: gas no ar */
        a->gas_ready = 0;
        return s->gas_boost;
    }
    return 0;
}

int ability_speed(const AbilityState *a)
{
    const VikingStats *s = viking_stats(a->viking);

    return a->turbo > 0 ? s->turbo_speed : s->speed;
}

int ability_attack_range(const AbilityState *a)
{
    const VikingStats *s = viking_stats(a->viking);

    return a->arm ? s->arm_range : s->sword_range;
}

int ability_blocks(const AbilityState *a)
{
    return a->viking == VIKING_OLAF && a->shield;
}

int ability_hitbox_h(const AbilityState *a)
{
    return (a->viking == VIKING_OLAF && a->duck) ? 10 : 20;
}

int ability_glide(const AbilityState *a, int vy)
{
    if (a->viking == VIKING_OLAF && a->shield && vy > 2) /* [013] */
        return 2;
    return vy;
}
