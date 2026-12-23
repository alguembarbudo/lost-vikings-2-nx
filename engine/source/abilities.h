/*
 * Habilidades dos vikings - The Lost Vikings 2 NX
 *
 * Cada funcao abaixo e pura (sem SDL) para poder ser coberta pelo self-test.
 * A evidencia vem dos textos do proprio jogo (TXT2):
 *   [009] Olaf: B bloqueia com o escudo (cima ou baixo)
 *   [011] Erik: B pula
 *   [012] Baelog: Y usa o braco bionico a distancia
 *   [013] Olaf: escudo na cabeca enquanto cai = planeio
 *   [014] Olaf: empurrar para baixo = encolhe com o escudo
 *   [016] Erik: B no auge do pulo = turbo boots
 *   [018] Erik: Y correndo = turbo (quebra paredes)
 *   [022] Erik: turbo boots subindo = quebra tetos
 *   [024] Baelog: Y + direcao = pega objetos distantes
 *   [034] Olaf: Y caindo = impulso aereo (gas)
 *   [035] Olaf: gas tambem quebra pisos
 * O que ainda depende de metadados nao mapeados (quebra de tiles, efeitos de
 * itens) fica marcado como PROTOTIPO no motor.
 */
#ifndef ABILITIES_H
#define ABILITIES_H

enum { VIKING_ERIK, VIKING_BAELOG, VIKING_OLAF, VIKING_COUNT };

/* acao do botao B (o "age" dos textos) */
enum { ACT_NONE, ACT_JUMP, ACT_SHIELD, ACT_SWORD };

typedef struct {
    int jump_power;   /* impulso do pulo */
    int speed;        /* velocidade horizontal base */
    int turbo_speed;  /* velocidade com turbo */
    int sword_range;  /* alcance da espada (B do Baelog) */
    int arm_range;    /* alcance do braco bionico (Y do Baelog) */
    int gas_boost;    /* impulso do gas (Y do Olaf no ar) */
} VikingStats;

typedef struct {
    int viking;
    int turbo;     /* quadros restantes de turbo */
    int air_jump;  /* turbo-pulo aereo ja usado */
    int gas_ready; /* gas disponivel (recarrega no chao) */
    int shield;    /* escudo levantado (segurado) */
    int duck;      /* encolhido (para baixo) */
    int arm;       /* braco bionico estendido neste quadro */
} AbilityState;

const VikingStats *viking_stats(int viking);
int viking_action(int viking);

void ability_reset(AbilityState *a, int viking);
void ability_tick(AbilityState *a);
void ability_hold(AbilityState *a, int shield, int duck);
void ability_grounded(AbilityState *a);
int ability_jump(AbilityState *a, int on_ground);
int ability_special(AbilityState *a, int on_ground, int falling);
int ability_speed(const AbilityState *a);
int ability_attack_range(const AbilityState *a);
int ability_blocks(const AbilityState *a);
int ability_hitbox_h(const AbilityState *a);
int ability_glide(const AbilityState *a, int vy);

#endif
