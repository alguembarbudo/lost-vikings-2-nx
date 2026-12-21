"""Shared metadata and ROM access for The Lost Vikings 2 (SNES, USA).

The ROM stores its assets as a PAK file: a table of 32-bit offsets relative to
the PAK base address (LoROM 0x8B8000), 341 entries in total.  Each entry is a
raw asset (often compressed with the game's LZ/RLE scheme, see decompress()).

Asset names and ROM metadata are adapted from AmiVikings2
(https://github.com/Last-Minute-Creations/AmiVikings2, MPL-2.0).
No game data is included here: everything is read from the user's own ROM.
"""
import hashlib
import os
import struct

ROM_MD5 = "6808b453828d6a6f228e3225055df4c4"
ROM_SIZE = 1024 * 1024
PAK_ADDRESS = 0x8B8000
LAST_PAK_FILE_SIZE = 38

ASSET_NAMES = [
    None,  # 0
    'font',  # 1
    'palette_hud',  # 2
    'hud_border',  # 3
    'hud_cursor_up',  # 4
    'hud_portrait_erik_active',  # 5
    'hud_portrait_baelog_active',  # 6
    'hud_portrait_olaf_active',  # 7
    'hud_portrait_fang_active',  # 8
    'hud_portrait_scorch_active',  # 9
    'hud_portrait_erik_inactive',  # 10
    'hud_portrait_baelog_inactive',  # 11
    'hud_portrait_olaf_inactive',  # 12
    'hud_portrait_fang_inactive',  # 13
    'hud_portrait_scorch_inactive',  # 14
    'hud_portrait_erik_dead',  # 15
    'hud_portrait_baelog_dead',  # 16
    'hud_portrait_olaf_dead',  # 17
    'hud_portrait_scorch_dead',  # 18
    'hud_portrait_fang_dead',  # 19
    'hud_portrait_unk1',  # 20
    'hud_portrait_unk2',  # 21
    'hud_hpbar',  # 22
    'hud_items',  # 23
    None,  # 24
    'tileset_w1',  # 25
    'tiledef_w1',  # 26
    'tilemap_bg_w1',  # 27
    'level_w1_a0_strt_defs',  # 28
    'level_w1_a0_strt_tiles',  # 29
    'level_w1_a1_st3w_defs',  # 30
    'level_w1_a1_st3w_tiles',  # 31
    'level_w1_a2_k3ys_defs',  # 32
    'level_w1_a2_k3ys_tiles',  # 33
    'level_w1_a3_trsh_defs',  # 34
    'level_w1_a3_trsh_tiles',  # 35
    'level_w1_a4_sw1m_defs',  # 36
    'level_w1_a4_sw1m_tiles',  # 37
    'level_w1_a5_tw0!_defs',  # 38
    'level_w1_a5_tw0!_tiles',  # 39
    'level_w1_a6_t1m3_defs',  # 40
    'level_w1_a6_t1m3_tiles',  # 41
    'palette_level_w2_k4rn_gysr',  # 42
    'tileset_w2',  # 43
    'tiledef_w2',  # 44
    'palette_level_w2_wzrd',  # 45
    'tilemap_bg_w2',  # 46
    'level_w2_a1_k4rn_defs',  # 47
    'level_w2_a1_k4rn_tiles',  # 48
    'level_w2_a2_b0mb_defs',  # 49
    'level_w2_a2_b0mb_tiles',  # 50
    'level_w2_a3_wzrd_defs',  # 51
    'level_w2_a3_wzrd_tiles',  # 52
    'level_w2_a4_blks_defs',  # 53
    'level_w2_a4_blks_tiles',  # 54
    'level_w2_a5_tlpt_defs',  # 55
    'level_w2_a5_tlpt_tiles',  # 56
    'level_w2_a6_gysr_defs',  # 57
    'level_w2_a6_gysr_tiles',  # 58
    'palette_level_w3_introship_outroship',  # 59
    'tileset_w3',  # 60
    'tiledef_w3',  # 61
    'tilemap_bg_w3',  # 62
    'level_w3_a3_drnk_defs',  # 63
    'level_w3_a3_drnk_tiles',  # 64
    'level_w3_a5_0v4l_defs',  # 65
    'level_w3_a5_0v4l_tiles',  # 66
    'level_w3_a6_t1n3_defs',  # 67
    'level_w3_a6_t1n3_tiles',  # 68
    'level_w3_a4_y0vr_defs',  # 69
    'level_w3_a4_y0vr_tiles',  # 70
    'level_w3_a2_r3t0_defs',  # 71
    'level_w3_a2_r3t0_tiles',  # 72
    'level_w3_a1_b3sv_defs',  # 73
    'level_w3_a1_b3sv_tiles',  # 74
    'palette_level_w4',  # 75
    'tileset_w4',  # 76
    'tiledef_w4',  # 77
    'tilemap_bg_w4',  # 78
    'level_w4_a1_d4rk_defs',  # 79
    'level_w4_a1_d4rk_tiles',  # 80
    'level_w4_a2_h4rd_defs',  # 81
    'level_w4_a2_h4rd_tiles',  # 82
    'level_w4_a3_hrdr_defs',  # 83
    'level_w4_a3_hrdr_tiles',  # 84
    'level_w4_a4_l0st_defs',  # 85
    'level_w4_a4_l0st_tiles',  # 86
    'level_w4_a5_0b0y_defs',  # 87
    'level_w4_a5_0b0y_tiles',  # 88
    'level_w4_a6_h0m3_defs',  # 89
    'level_w4_a6_h0m3_tiles',  # 90
    'palette_level_b4dd_d4dy_prison',  # 91
    'tileset_w5',  # 92
    'tiledef_w5',  # 93
    'tilemap_bg_w5',  # 94
    'level_w5_a1_shck_defs',  # 95
    'level_w5_a1_shck_tiles',  # 96
    'level_w5_a3_h3ll_defs',  # 97
    'level_w5_a3_h3ll_tiles',  # 98
    'level_w5_a4_4rgh_defs',  # 99
    'level_w5_a4_4rgh_tiles',  # 100
    'level_w5_a2_tnnl_defs',  # 101
    'level_w5_a2_tnnl_tiles',  # 102
    'level_w5_a5_b4dd_defs',  # 103
    'level_w5_a5_b4dd_tiles',  # 104
    'level_w5_a6_d4dy_defs',  # 105
    'level_w5_a6_d4dy_tiles',  # 106
    'palette_sprite_erik',  # 107
    'palette_sprite_fang',  # 108
    'palette_sprite_scorch',  # 109
    'palette_sprite_baelog',  # 110
    'palette_sprite_olaf',  # 111
    'frames_erik',  # 112
    'frames_erik',  # 113
    'frames_baelog',  # 114
    'frames_baelog',  # 115
    'frames_fang',  # 116
    'frames_fang',  # 117
    'frames_scorch',  # 118
    'frames_scorch',  # 119
    'frames_olaf',  # 120
    'frames_olaf',  # 121
    'frames_special',  # 122
    'baelog_hand',  # 123
    'fart',  # 124
    'hud_cursor_down',  # 125
    'palette_dunno_02_w1_w2_w3_w4_w5_outroship',  # 126
    'items_keys',  # 127
    None,  # 128
    'projectile_fireball',  # 129
    'tile_pipe',  # 130
    'bomb',  # 131
    'push_block',  # 132
    'projectile_fireball_from_top',  # 133
    'interact_key_slots_1',  # 134
    'dunno_1_magic',  # 135
    'cursor_hammer',  # 136
    'interact_button',  # 137
    'interact_switch',  # 138
    'interact_help_box',  # 139
    'obstacle_spike_ball_underwater_3',  # 140
    'obstacle_spike_up',  # 141
    None,  # 142
    None,  # 143
    'palette_dunno_01_w1',  # 144
    None,  # 145
    None,  # 146
    'interact_grapple_anchor',  # 147
    None,  # 148
    'items_specials_w1',  # 149
    None,  # 150
    'palette_dunno_05_w2',  # 151
    'platform_grass',  # 152
    'door_bolted',  # 153
    None,  # 154
    'gas',  # 155
    'bounce_bone',  # 156
    'tile_elevator_updown1',  # 157
    'items_specials_w2',  # 158
    'obstacle_drill_up',  # 159
    'items_specials_w3',  # 160
    'dunno_2',  # 161
    'tile_corner1',  # 162
    None,  # 163
    None,  # 164
    'door_skull',  # 165
    'palette_dunno_13_0v4l_t1n3_y0vr_r3t0_b3sv',  # 166
    'dunno_3',  # 167
    'dunno_4_ball',  # 168
    'projectile_dunno2',  # 169
    'palette_dunno_15_w4',  # 170
    'projectile_rock',  # 171
    'items_specials_w4',  # 172
    'platform_wood',  # 173
    None,  # 174
    'dunno_5',  # 175
    None,  # 176
    'tile_corner2',  # 177
    'obstacle_spear_left',  # 178
    'obstacle_spear_up',  # 179
    None,  # 180
    'tile_block_crush',  # 181
    'obstacle_spike_ball_underwater',  # 182
    'items_torch',  # 183
    None,  # 184
    None,  # 185
    'dunno_6_ball',  # 186
    'projectile_banana',  # 187
    'obstacle_spike_ball_underwater_2',  # 188
    'item_keycards',  # 189
    'interact_key_slots_2',  # 190
    'palette_dunno_17_w5',  # 191
    'platform_future',  # 192
    None,  # 193
    None,  # 194
    'tile_elevator_updown2',  # 195
    'items_specials_w5',  # 196
    'obstacle_zap2',  # 197
    'obstacle_zap',  # 198
    'projectile_dunno1',  # 199
    'dunno_7',  # 200
    'enemy_spikes',  # 201
    'enemy_poof',  # 202
    'enemy_jelly',  # 203
    'enemy_fish',  # 204
    'enemy_skeleton',  # 205
    'palette_dunno_03_st3w_k3ys_trsh',  # 206
    'enemy_vamp',  # 207
    'palette_sprite_w1_enemy',  # 208
    'enemy_knight',  # 209
    'palette_dunno_06_w2',  # 210
    'enemy_wizard',  # 211
    'palette_dunno_31',  # 212
    'projectile_magic',  # 213
    'palette_dunno_04_k4rn_gysr',  # 214
    'palette_dunno_08_wzrd',  # 215
    'palette_dunno_07_b0mb',  # 216
    'palette_dunno_09_blks',  # 217
    'palette_dunno_10_tlpt',  # 218
    'enemy_pirate',  # 219
    'palette_dunno_11_drnk_0v4l_y0vr_r3t0_b3sv',  # 220
    'enemy_corsair',  # 221
    'palette_dunno_12_drnk_0v4l_y0vr_r3t0_b3sv',  # 222
    None,  # 223
    'obstacle_flame',  # 224
    'enemy_montezuma',  # 225
    'palette_dunno_16_w4',  # 226
    'enemy_monkey',  # 227
    'palette_dunno_14_w4',  # 228
    'enemy_vine',  # 229
    'enemy_robot',  # 230
    'palette_dunno_18_shck_h3ll_4rgh_tnnl_d4dy',  # 231
    'enemy_xeno',  # 232
    'palette_sprite_w5_xeno',  # 233
    'palette_dunno_19_continue',  # 234
    'level_continue_tiles',  # 235
    'level_continue_bg',  # 236
    'tiledef_continue_bg',  # 237
    'tileset_continue_bg',  # 238
    'level_continue_defs',  # 239
    'palette_dunno_23_continue',  # 240
    'continue_chars',  # 241
    'palette_dunno_38_menu',  # 242
    'level_menu_tiles',  # 243
    'tileset_menu',  # 244
    'level_menu_defs',  # 245
    'level_menu_defs_alt',  # 246
    'palette_dunno_32',  # 247
    'palette_logo_interplay',  # 248
    'level_logo_interplay_tiles',  # 249
    'tiledef_logo_interplay',  # 250
    'tileset_logo_interplay',  # 251
    'level_logo_interplay_initial_defs',  # 252
    'palette_logo_blizzard',  # 253
    'level_logo_blizzard_tiles',  # 254
    'tiledef_logo_blizzard',  # 255
    'tileset_logo_blizzard',  # 256
    'level_logo_blizzard_defs',  # 257
    'cursor_password',  # 258
    'logo_gameover_a',  # 259
    None,  # 260
    'palette_dunno_22_continue',  # 261
    'continue_valkyrie',  # 262
    None,  # 263
    None,  # 264
    None,  # 265
    None,  # 266
    None,  # 267
    'palette_dunno_20_continue',  # 268
    None,  # 269
    None,  # 270
    None,  # 271
    None,  # 272
    'palette_level_w2_b0mb',  # 273
    'palette_level_w2_blks_tlpt',  # 274
    None,  # 275
    'item_machine_parts',  # 276
    'item_capacitor',  # 277
    'npc_witch',  # 278
    'npc_mage',  # 279
    'npc_gypsy',  # 280
    'npc_shaman',  # 281
    'npc_connor',  # 282
    'npc_kid',  # 283
    'palette_level_w1_strt_t1m3',  # 284
    'palette_level_w1_st3w_tw0!',  # 285
    'palette_level_w1_k3ys_sw1m',  # 286
    'palette_level_w1_trsh',  # 287
    'palette_level_h3ll',  # 288
    'palette_level_4rgh',  # 289
    'palette_level_tnnl',  # 290
    'palette_level_shck',  # 291
    'npc_time_machine',  # 292
    'anim_water_w3',  # 293
    'anim_water_w2',  # 294
    'anim_water_w1',  # 295
    'enemy_tomator',  # 296
    'palette_sprite_tomator',  # 297
    'anim_water_w4',  # 298
    'anim_water_w5',  # 299
    'anim_burning_rope_w3',  # 300
    'palette_dunno_21_continue',  # 301
    'logo_lv2_a',  # 302
    'logo_lv2_b',  # 303
    'anim_zap_w5',  # 304
    'level_logo_interplay_alt_defs',  # 305
    'palette_dunno_33',  # 306
    'bubbles',  # 307
    None,  # 308
    'palette_dunno_36_cutscene_spaceship',  # 309
    'level_cutscene_spaceship_tiles',  # 310
    'level_cutscene_spaceship_bg',  # 311
    None,  # 312
    'dunno_13_tech_tiles',  # 313
    'level_cutscene_spaceship_post_world_defs',  # 314
    'cutscene_screens',  # 315
    'cutscene_fist',  # 316
    'palette_dunno_34_cutscene_spaceship',  # 317
    'palette_dunno_37_cutscene_spaceship',  # 318
    'level_cutscene_intro_viking_ship_defs',  # 319
    'level_cutscene_viking_ship_tiles',  # 320
    'level_cutscene_intro_prison_defs',  # 321
    'level_cutscene_intro_prison_tiles',  # 322
    'level_cutscene_viking_outro_ship_defs',  # 323
    'palette_dunno_29_introship_prison',  # 324
    'palette_dunno_30_introship_prison',  # 325
    'enemy_roboknight',  # 326
    'level_cutscene_credits_w1_defs',  # 327
    'level_cutscene_credits_w3_defs',  # 328
    'level_cutscene_credits_w2_defs',  # 329
    'level_cutscene_credits_w4_defs',  # 330
    'level_cutscene_credits_w5_defs',  # 331
    'level_cutscene_spaceship_end_defs',  # 332
    'cutscene_lolipop',  # 333
    'palette_dunno_35',  # 334
    'tile_corner3',  # 335
    'palette_dunno_24_continue',  # 336
    'palette_dunno_25_continue',  # 337
    'palette_dunno_26_continue',  # 338
    'palette_dunno_27_continue',  # 339
    None,  # 340
]


def snes_to_rom(addr):
    """LoROM mapping (banks 0x00-0x7F mirrored at 0x80-0xFF)."""
    addr &= 0x3FFFFF
    return (((addr >> 16) & 0x7F) << 15) | (addr & 0x7FFF)


def read_toc(rom):
    """Return [(index, rom_offset, size, name)] for every PAK entry."""
    base = snes_to_rom(PAK_ADDRESS)
    first = struct.unpack_from("<I", rom, base)[0]
    count = first // 4
    offsets = struct.unpack_from("<%dI" % count, rom, base)
    toc = []
    for i, rel in enumerate(offsets):
        off = snes_to_rom(rel + PAK_ADDRESS)
        if i + 1 < count:
            size = snes_to_rom(offsets[i + 1] + PAK_ADDRESS) - off
        else:
            size = LAST_PAK_FILE_SIZE
        name = ASSET_NAMES[i] if i < len(ASSET_NAMES) else None
        toc.append((i, off, size, name or "unk"))
    return toc


def load_rom(path):
    rom = open(path, "rb").read()
    if len(rom) == ROM_SIZE + 512:
        rom = rom[512:]
    if len(rom) != ROM_SIZE:
        raise ValueError("unexpected ROM size %d (expected 1 MiB USA ROM)" % len(rom))
    return rom


def rom_md5(rom):
    return hashlib.md5(rom).hexdigest()


def extract_raw_assets(rom):
    """Return an OrderedDict index -> (name, raw_bytes) read straight from the ROM."""
    out = {}
    for idx, off, size, name in read_toc(rom):
        out[idx] = (name, rom[off:off + size])
    return out


def u16(d, p):
    return d[p] | (d[p + 1] << 8)


def decompress(data):
    """SNES RLE/LZ decompressor used by LV2. Returns (decoded, bytes_used)."""
    size = u16(data, 0)
    if size == 0:
        raise ValueError("size=0")
    pos = 2
    table = bytearray(4096)
    wpos = 0
    out = bytearray()
    while len(out) < size:
        if pos >= len(data):
            raise ValueError("eof ctrl")
        ctrl = data[pos]
        pos += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if (ctrl >> bit) & 1:
                if pos >= len(data):
                    raise ValueError("eof raw")
                val = data[pos]
                pos += 1
                out.append(val)
                table[wpos] = val
                wpos = (wpos + 1) & 0xFFF
            else:
                if pos + 1 >= len(data):
                    raise ValueError("eof copy")
                ctl = u16(data, pos)
                pos += 2
                rpos = ctl & 0xFFF
                rend = ((ctl >> 12) + 3 + rpos) & 0xFFF
                while rpos != rend:
                    val = table[rpos]
                    rpos = (rpos + 1) & 0xFFF
                    out.append(val)
                    table[wpos] = val
                    wpos = (wpos + 1) & 0xFFF
                    if len(out) > size:
                        break
    return bytes(out[:size]), pos


def find_rom(hint=None):
    """Locate the USA ROM: explicit path, $LV2_ROM, ./roms/*.smc, common downloads."""
    cands = []
    if hint:
        cands.append(hint)
    if os.environ.get("LV2_ROM"):
        cands.append(os.environ["LV2_ROM"])
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    for d in (os.path.join(root, "roms"), os.path.join(root, "rom"), root, here):
        if os.path.isdir(d):
            for f in sorted(os.listdir(d)):
                if f.lower().endswith((".smc", ".sfc")):
                    cands.append(os.path.join(d, f))
    home = os.path.expanduser("~")
    cands.append(os.path.join(home, "Downloads", "Lost Vikings II, The (U) [!].smc"))
    for c in cands:
        if c and os.path.isfile(c):
            return c
    raise FileNotFoundError("ROM not found; pass --rom PATH or set LV2_ROM")


def self_test(rom):
    md5 = rom_md5(rom)
    if md5 != ROM_MD5:
        print("warning: ROM md5 %s differs from the validated USA ROM %s" % (md5, ROM_MD5))
    return md5


if __name__ == "__main__":
    import sys
    rom = load_rom(find_rom(sys.argv[1] if len(sys.argv) > 1 else None))
    print("ROM md5:", self_test(rom))
    toc = read_toc(rom)
    print("entries:", len(toc), "non-empty:", sum(1 for t in toc if t[2] > 0))
    for idx, off, size, name in toc[:6]:
        print("  %3d  off=0x%06X size=%6d  %s" % (idx, off, size, name))
    for idx, off, size, name in toc[-4:]:
        print("  %3d  off=0x%06X size=%6d  %s" % (idx, off, size, name))
