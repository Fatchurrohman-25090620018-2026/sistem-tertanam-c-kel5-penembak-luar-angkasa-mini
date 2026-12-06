/*
 * game.c -- SPACE SHOOTER GALAXY DX (Penembak Luar Angkasa Mini)
 * game.c -- GALAXY STRIKER DX (Penembak Luar Angkasa Mini - Edisi Arcade)
 *           untuk RV32 Game Kit (FPGA Basys 3 & Laptop SDL2)
 *
 * Kepatuhan Ketentuan Jobsheet (Bagian C.5, F Langkah 6, G & G.3):
 * Kepatuhan Ketentuan Jobsheet (Bagian C.5, F Langkah 6, G, G.3, G.4):
 *   - Hanya memakai API dari hal.h (tanpa printf, malloc, float, pustaka standar).
 *   - Struktur 4 fungsi utama: game_init, game_input, game_update, game_draw.
 *   - Sinkron 60 FPS menggunakan wait_vsync().
 *   - Kontrol keyboard: Panah Kiri/Kanan (atau A/D) gerak horizontal,
 *     Panah Atas/Bawah (atau W/S) gerak maju/mundur di zona bawah,
 *     Spasi (tembak), Enter (mulai/ulang), P (jeda), ESC (menu).
 *   - Kontrol keyboard:
 *       * Panah Kiri/Kanan (A/D) : gerak pesawat (di menu: pilih pesawat)
 *       * Panah Atas/Bawah (W/S) : gerak maju/mundur zona bawah (di menu: level)
 *       * Spasi                  : tembak plasma
 *       * X / B / Shift          : aktifkan NOVA BOMB (shockwave penghapus peluru)
 *       * P                      : jeda (pause)
 *       * Enter / ESC            : mulai / lanjut / kembali ke menu
 *   - Skor tampil di HUD layar VGA dan 7-segment Basys 3 (score_show).
 *   - Wave 1-3: 3 baris musuh (3x7 = 21 musuh) bergerak berbaris kiri-kanan
 *     dan turun saat menyentuh tepi.
 *     dan turun saat menyentuh tepi, ditambah serangan menukik (Dive Raider)
 *     dan Ring-Turret UFO penembak radial.
 *   - Wave 4: Pertarungan FINAL BOSS Mothership 2 fase lengkap dengan
 *     Boss HP Bar, orb kembar, radial burst, dan MEGA PLASMA BEAM!
 *   - Maksimal 3 peluru pemain aktif di layar (MAX_PBULLETS = 3).
 *   - Kondisi kalah (musuh mencapai baris pemain / nyawa habis) & menang
 *     (semua gelombang + Final Boss Mothership hancur), dapat diulang tanpa reset.
 *   - Rendering diferensial murni (tanpa fb_clear setiap frame) agar bebas kedip.
 *   - Gerak halus fixed-point (x16, geser >> 4), tanpa kali/bagi di loop utama.
 *
 * Sumber Aset Visual (disesuaikan ke 4-bpp 160x120 untuk RV32 Game Kit):
 *   - Sprite pesawat, turret cincin, boss carrier, dan lencana power-up
 * Sumber Aset Visual (diadaptasi ke 4-bpp 160x120 untuk RV32 Game Kit):
 *   - Desain sprite pesawat, turret cincin, boss carrier, dan lencana power-up
 *     diadaptasi dari paket aset "spaceshooter_ByJanaChumi".
 */

#include "hal.h"

/* ---- Palet Warna 4-bit (16 Warna RGB332, Indeks 0 = Transparan) --------- */
#define RGB332(r, g, b) ((uint8_t)(((r) & 0xE0) | (((g) & 0xE0) >> 3) | (((b) & 0xC0) >> 6)))

static const uint8_t PALETTE[16] = {
    0x00,                   /* 0: Transparan                        */
    RGB332(255, 255, 255),  /* 1: Putih terang (kokpit, inti laser) */
    RGB332(192, 192, 192),  /* 2: Perak / abu terang (rangka kapal) */
    RGB332(64,  64,  96),   /* 3: Abu gelap kebiruan (armor gelap)  */
    RGB332(255, 32,  0),    /* 4: Merah terang (orb musuh, hati)    */
    RGB332(160, 0,   0),    /* 5: Merah gelap (shading)             */
    RGB332(255, 128, 0),    /* 6: Oranye (api pendorong, turret)    */
    RGB332(255, 224, 0),    /* 7: Kuning emas (inti ledakan/badge)  */
    RGB332(0,   224, 255),  /* 8: Cyan neon (shield bubble, laser)  */
    RGB332(0,   96,  255),  /* 9: Biru terang (inti interceptor)    */
    RGB332(160, 32,  255),  /* A: Ungu neon                         */
    RGB332(160, 32,  255),  /* A: Ungu neon (pesawat TITAN)         */
    RGB332(255, 32,  192),  /* B: Magenta cerah (cruiser musuh)     */
    RGB332(32,  255, 64),   /* C: Hijau neon (pesawat pemain/plasma)*/
    RGB332(32,  255, 64),   /* C: Hijau neon (pesawat VIPER/plasma) */
    RGB332(0,   128, 32),   /* D: Hijau gelap (bayangan pesawat)    */
    RGB332(128, 224, 255),  /* E: Cyan es (kilau kaca & perisai)    */
    RGB332(192, 64,  0)     /* F: Oranye tua / perunggu             */
};

/* Warna bintang latar (unik agar tidak bentrok dengan piksel sprite) */
/* Warna unik untuk bintang & partikel agar tidak merusak sprite saat dihapus */
#define STAR_COL_DIM    RGB332(32, 32, 128)
#define STAR_COL_MID    RGB332(64, 96, 192)
#define STAR_COL_BRIGHT RGB332(192, 224, 192)
#define PART_COL_FIRE   RGB332(255, 160, 64)
#define PART_COL_CYAN   RGB332(64, 224, 192)
#define PART_COL_MAG    RGB332(224, 64, 192)
#define WAVE_COL_SHOCK  RGB332(96, 224, 255)

#define COL_HUD_LINE    RGB332(32, 96, 192)
#define COL_SHADOW      RGB332(64, 32, 128)
#define COL_DARKGREEN   RGB332(0, 128, 64)
#define COL_GOLD        RGB332(255, 192, 0)

/* ---- Konstanta Arena & Objek -------------------------------------------- */
#define HUD_H           11
#define PLAY_LEFT       4
#define PLAY_RIGHT      156

#define PLAYER_W        14
#define PLAYER_H        12
#define PLAYER_BASE_Y   104
#define PLAYER_MIN_Y    95
#define PLAYER_MIN_Y    94
#define PLAYER_MAX_Y    106
#define PLAYER_SPEED_X  28      /* 1.75 px/frame (fixed-point x16) */
#define PLAYER_SPEED_Y  18      /* 1.125 px/frame */
#define PLAYER_LIVES    3
#define PLAYER_MAXLIVES 4
#define PLAYER_MAXBOMBS 3

#define ENEMY_ROWS      3
#define ENEMY_COLS      7
#define ENEMY_COUNT     (ENEMY_ROWS * ENEMY_COLS)
#define ENEMY_W         14      /* slot lebar maks (baris 0: 14x10, baris 1-2: 12x10) */
#define ENEMY_H         10
#define ENEMY_SPACING_Y 12
#define ENEMY_STEP_X    2

#define UFO_W           12
#define UFO_H           12
#define UFO_Y           12

#define BOSS_W          26
#define BOSS_H          14
#define BOSS_WAVE       4
#define MAX_WAVES       4

#define MAX_PBULLETS    3       /* Sesuai petunjuk jobsheet: maks 3 peluru pemain */
#define MAX_EBULLETS    16      /* Mendukung pola orb kembar & radial burst */
#define PBULLET_MAX_W   7       /* Twin laser lebar 7 px, single/spread 3 px */
#define MAX_EBULLETS    18      /* Mendukung pola orb kembar & radial burst */
#define PBULLET_H       6
#define EBULLET_SIZE    3

#define SHIELD_COUNT    3
#define SHIELD_COLS     6
#define SHIELD_ROWS     3
#define SHIELD_CW       3
#define SHIELD_CH       2       /* total 18x6 piksel per perisai */
#define SHIELD_Y        85
#define SHIELD_Y        84

#define MAX_STARS       28
#define MAX_STARS       30
#define MAX_PARTS       24
#define MAX_BOOMS       8
#define MAX_POPUPS      4
#define MAX_POWERUPS    3

/* ---- Aset Sprite 4-bit per Piksel (Diadaptasi dari spaceshooter_ByJanaChumi) */
/* ---- Aset Sprite 4-bit per Piksel (Adaptasi spaceshooter_ByJanaChumi) --- */

/* Pesawat Pemain (Neon-Green Sleek Interceptor + Twin Wing Cannons): 14x12 (84 byte) */
static const uint8_t SPR_PLAYER[84] = {
/* Pesawat VIPER (Hijau Neon) & TITAN (Ungu Neon via remap): 14x12 (84 byte) */
static const uint8_t SPR_PLAYER_VIPER[84] = {
    0x00, 0x00, 0x00, 0xCC, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xDC, 0x1C, 0xCD, 0x00, 0x00,
    0x00, 0x2D, 0xC2, 0x11, 0x2C, 0xD2, 0x00,
    0x0D, 0x2C, 0x21, 0xEE, 0x12, 0xC2, 0xD0,
    0xDC, 0x22, 0x1E, 0x11, 0xE1, 0x22, 0xCD,
    0xC2, 0x22, 0x22, 0x22, 0x22, 0x22, 0x2C,
    0xCC, 0x22, 0xCC, 0xCC, 0xCC, 0x22, 0xCC,
    0xC2, 0x2C, 0xCC, 0xDD, 0xCC, 0xC2, 0x2C,
    0x02, 0xCD, 0xC0, 0x00, 0x0C, 0xDC, 0x20,
    0x0C, 0xC0, 0xD0, 0x00, 0x0D, 0x0C, 0xC0,
    0x00, 0xC0, 0x00, 0x00, 0x00, 0x0C, 0x00,
    0x00, 0xD0, 0x00, 0x00, 0x00, 0x0D, 0x00
};

/* Pesawat NOVA (Delta Striker Putih-Oranye, items/3.png): 14x12 (84 byte) */
static const uint8_t SPR_PLAYER_NOVA[84] = {
    0x00, 0x00, 0xF2, 0x11, 0x2F, 0x00, 0x00,
    0x00, 0x0F, 0x21, 0x11, 0x12, 0xF0, 0x00,
    0x00, 0x0F, 0x22, 0x66, 0x22, 0xF0, 0x00,
    0x00, 0xF2, 0x16, 0x76, 0x61, 0x2F, 0x00,
    0x00, 0x22, 0x12, 0x22, 0x21, 0x22, 0x00,
    0x0F, 0x21, 0x22, 0x88, 0x22, 0x12, 0xF0,
    0x02, 0x12, 0x22, 0xEE, 0x22, 0x21, 0x20,
    0x21, 0x12, 0x00, 0x00, 0x00, 0x21, 0x12,
    0x21, 0x20, 0x00, 0x00, 0x00, 0x02, 0x12,
    0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21,
    0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x22,
    0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06
};

/* Musuh Baris 0 (Magenta Twin-Pod Cruiser, 30 poin): 14x10 (70 byte) */
static const uint8_t SPR_ENEMY_0[70] = {
    0x00, 0x30, 0x00, 0x00, 0x00, 0x03, 0x00,
    0x03, 0x33, 0x00, 0x00, 0x00, 0x33, 0x30,
    0x3B, 0xB3, 0x00, 0x33, 0x00, 0x3B, 0xB3,
    0x3B, 0xBB, 0xBB, 0xBB, 0xBB, 0xBB, 0xB3,
    0x3B, 0xB3, 0xB2, 0xBB, 0x2B, 0x3B, 0xB3,
    0x00, 0xB3, 0xB2, 0x11, 0x2B, 0x3B, 0x00,
    0x00, 0x03, 0xB2, 0x1E, 0x2B, 0x30, 0x00,
    0x00, 0x00, 0xBB, 0x22, 0xBB, 0x00, 0x00,
    0x00, 0x00, 0x0B, 0xBB, 0xB0, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x33, 0x00, 0x00, 0x00
};

/* Musuh Baris 1 (Dark Stealth Fighter inti Hijau Neon, 20 poin): 12x10 (60 byte) */
static const uint8_t SPR_ENEMY_1[60] = {
    0x30, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x33, 0x00, 0x00, 0x00, 0x00, 0x33,
    0x32, 0x30, 0x33, 0x33, 0x03, 0x23,
    0x32, 0x33, 0x33, 0x33, 0x33, 0x23,
    0x33, 0x33, 0x3C, 0xC3, 0x33, 0x33,
    0x03, 0x33, 0xCC, 0xCC, 0x33, 0x30,
    0x00, 0x33, 0xCD, 0xDC, 0x33, 0x00,
    0x00, 0x33, 0x3D, 0xD3, 0x33, 0x00,
    0x00, 0x03, 0x33, 0x33, 0x30, 0x00,
    0x00, 0x00, 0x03, 0x30, 0x00, 0x00
};

/* Musuh Baris 2 (Dark Interceptor inti Biru-Cyan, 10 poin): 12x10 (60 byte) */
static const uint8_t SPR_ENEMY_2[60] = {
    0x30, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x33, 0x00, 0x00, 0x00, 0x00, 0x33,
    0x32, 0x30, 0x33, 0x33, 0x03, 0x23,
    0x32, 0x33, 0x33, 0x33, 0x33, 0x23,
    0x33, 0x33, 0x39, 0x93, 0x33, 0x33,
    0x03, 0x33, 0x98, 0x89, 0x33, 0x30,
    0x00, 0x33, 0x99, 0x99, 0x33, 0x00,
    0x00, 0x33, 0x39, 0x93, 0x33, 0x00,
    0x00, 0x03, 0x33, 0x33, 0x30, 0x00,
    0x00, 0x00, 0x03, 0x30, 0x00, 0x00
};

/* Orange Ring-Turret Raider (Penembak Peluru Radial, 100 poin): 12x12 (72 byte) */
static const uint8_t SPR_UFO[72] = {
    0x00, 0x02, 0x22, 0x22, 0x20, 0x00,
    0x00, 0x22, 0x22, 0x22, 0x22, 0x00,
    0x02, 0x23, 0x00, 0x00, 0x32, 0x20,
    0x3F, 0xFF, 0xF3, 0x3F, 0xFF, 0xF3,
    0x22, 0x6F, 0x2E, 0xE2, 0xF6, 0x22,
    0x22, 0x6F, 0x2E, 0x12, 0xF6, 0x22,
    0x22, 0x0F, 0x2E, 0xE2, 0xF0, 0x22,
    0x22, 0x0F, 0xF2, 0x2F, 0xF0, 0x22,
    0x22, 0x20, 0xF2, 0x2F, 0x02, 0x22,
    0x02, 0x20, 0xFF, 0xFF, 0x02, 0x20,
    0x00, 0x22, 0x2F, 0xF2, 0x22, 0x00,
    0x00, 0x02, 0x23, 0x32, 0x20, 0x00
};

/* Mothership Final Boss (Perak-Magenta-Inti Hijau, 500 poin): 26x14 (182 byte) */
static const uint8_t SPR_BOSS[182] = {
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x33, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x33, 0x33, 0x33, 0x22, 0x00, 0x00, 0x00, 0x00,
    0x22, 0x00, 0x00, 0x22, 0x22, 0x33, 0x33, 0x33, 0x22, 0x22, 0x00, 0x00, 0x22,
    0x22, 0x20, 0x03, 0x22, 0x32, 0x33, 0x33, 0x33, 0x23, 0x22, 0x30, 0x02, 0x22,
    0x02, 0x22, 0x20, 0x22, 0x33, 0x32, 0x33, 0x23, 0x33, 0x22, 0x02, 0x22, 0x20,
    0x00, 0x22, 0x22, 0x22, 0x33, 0x22, 0x33, 0x22, 0x33, 0x22, 0x22, 0x22, 0x00,
    0x00, 0x22, 0xBB, 0xBB, 0xBB, 0x22, 0x33, 0x22, 0xBB, 0xBB, 0xBB, 0x22, 0x00,
    0x00, 0x02, 0x22, 0xBB, 0xBB, 0x22, 0x22, 0x22, 0xBB, 0xBB, 0x22, 0x20, 0x00,
    0x00, 0x00, 0x22, 0x2B, 0x33, 0x22, 0xCC, 0x22, 0x33, 0xB2, 0x22, 0x00, 0x00,
    0x00, 0x00, 0x02, 0x2B, 0x33, 0x32, 0xC1, 0x23, 0x33, 0xB2, 0x20, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xB2, 0x23, 0x3C, 0xCC, 0xC3, 0x32, 0x2B, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x32, 0xDD, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xB2, 0x00, 0x2B, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x62, 0x00, 0x26, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* Ledakan Frame 1 (Inti Putih-Kuning Terang): 12x12 (72 byte) */
/* Ledakan Frame 1 & 2: 12x12 (72 byte) */
static const uint8_t SPR_BOOM_1[72] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x06, 0x00, 0x00, 0x00,
    0x00, 0x0F, 0x07, 0x60, 0xF0, 0x00,
    0x00, 0x06, 0x71, 0x76, 0x00, 0x00,
    0x00, 0x67, 0x11, 0x17, 0x60, 0x00,
    0x0F, 0x71, 0x11, 0x11, 0x7F, 0x00,
    0x00, 0x67, 0x11, 0x17, 0x60, 0x00,
    0x00, 0x06, 0x71, 0x76, 0x00, 0x00,
    0x00, 0x0F, 0x67, 0x0F, 0x00, 0x00,
    0x00, 0x00, 0x06, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* Ledakan Frame 2 (Percikan Api Menyebar): 12x12 (72 byte) */
static const uint8_t SPR_BOOM_2[72] = {
    0x0F, 0x00, 0x06, 0x00, 0x00, 0xF0,
    0x00, 0x60, 0x00, 0x06, 0x00, 0x00,
    0x00, 0x07, 0xF0, 0xF7, 0x00, 0x00,
    0xF0, 0x06, 0x00, 0x06, 0x00, 0xF0,
    0x06, 0x00, 0x07, 0x00, 0x06, 0x00,
    0x00, 0xF0, 0x70, 0x70, 0xF0, 0x00,
    0x06, 0x00, 0x07, 0x00, 0x06, 0x00,
    0xF0, 0x06, 0x00, 0x06, 0x00, 0xF0,
    0x00, 0x07, 0xF0, 0xF7, 0x00, 0x00,
    0x00, 0x60, 0x00, 0x06, 0x00, 0x00,
    0x0F, 0x00, 0x06, 0x00, 0x00, 0xF0,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* Ikon Hati HUD: 8x7 (28 byte) */
static const uint8_t SPR_HEART[28] = {
    0x04, 0x40, 0x04, 0x40,
    0x41, 0x44, 0x44, 0x44,
    0x41, 0x44, 0x44, 0x45,
    0x44, 0x44, 0x44, 0x55,
    0x04, 0x44, 0x44, 0x50,
    0x00, 0x44, 0x45, 0x00,
    0x00, 0x04, 0x50, 0x00
};

static const uint8_t *const enemy_sprites[ENEMY_ROWS] = {
    SPR_ENEMY_0, SPR_ENEMY_1, SPR_ENEMY_2
};
static const uint8_t enemy_widths[ENEMY_ROWS] = { 14, 12, 12 };
static const uint8_t enemy_popup_col[ENEMY_ROWS] = {
    COLOR_MAGENTA, COLOR_GREEN, COLOR_CYAN
};
static const int enemy_points[ENEMY_ROWS] = { 30, 20, 10 };
static const int shield_x_pos[SHIELD_COUNT] = { 24, 70, 116 };

/* Tabel vektor tembakan radial 8 arah (fixed-point x16, tanpa sin/cos) */
/* Karakteristik 3 Pesawat Pemain (0=VIPER, 1=NOVA, 2=TITAN) */
static const char *const ship_names[3] = { "VIPER", "NOVA", "TITAN" };
static const uint8_t ship_speed_x[3] = { 28, 34, 24 };
static const uint8_t ship_speed_y[3] = { 18, 22, 16 };
static const uint8_t ship_fire_cd[3] = { 9,  7,  10 };
static const uint8_t ship_laser_col[3] = { 12, 6, 10 }; /* Hijau, Oranye, Ungu */

/* Vektor 8 arah (radial burst) dan 16 arah (shockwave Nova Bomb) */
static const int8_t RAD_VX[8] = {   0,  13,  18,  13,   0, -13, -18, -13 };
static const int8_t RAD_VY[8] = {  18,  13,   0, -13, -18, -13,   0,  13 };

static const int8_t RING_DX[16] = {  16, 15, 11,  6,  0, -6, -11, -15, -16, -15, -11, -6,  0,  6, 11, 15 };
static const int8_t RING_DY[16] = {   0,  6, 11, 15, 16, 15,  11,   6,   0,  -6, -11, -15, -16, -15, -11, -6 };

/* ---- Fungsi Gambar Pixel Art & Efek Komersial (Memakai hal.h) ----------- */
static void draw_sprite_4bpp(int x, int y, int w, int h, const uint8_t *data,
                             uint8_t tint, int min_y)
                             uint8_t tint, int min_y, uint8_t purple_remap)
{
    int bytes_per_row = w >> 1;
    const uint8_t *row_ptr = data;
    for (int row = 0; row < h; row++) {
        int py = y + row;
        if (py >= min_y && py < SCREEN_H - 1) {
            for (int col = 0; col < bytes_per_row; col++) {
                uint8_t packed = row_ptr[col];
                uint8_t p1 = packed >> 4;
                uint8_t p2 = packed & 0x0F;
                int px = x + (col << 1);

                if (p1 && px >= 0 && px < SCREEN_W) {
                    if (purple_remap) {
                        if (p1 == 12) p1 = 10;
                        else if (p1 == 13) p1 = 11;
                    }
                    fb_pixel(px, py, tint ? tint : PALETTE[p1]);
                }
                if (p2 && (px + 1) >= 0 && (px + 1) < SCREEN_W) {
                    if (purple_remap) {
                        if (p2 == 12) p2 = 10;
                        else if (p2 == 13) p2 = 11;
                    }
                    fb_pixel(px + 1, py, tint ? tint : PALETTE[p2]);
                }
            }
        }
        row_ptr += bytes_per_row;
    }
}

/* Cincin Energy Shield Bubble di sekeliling pesawat pemain (ala example.png) */
static void draw_player_ship(int px, int py, int ship_id, int min_y)
{
    const uint8_t *spr = (ship_id == 1) ? SPR_PLAYER_NOVA : SPR_PLAYER_VIPER;
    uint8_t remap = (ship_id == 2) ? 1 : 0;
    draw_sprite_4bpp(px, py, PLAYER_W, PLAYER_H, spr, 0, min_y, remap);
}

/* Cincin Energy Shield Bubble di sekeliling pesawat pemain */
static void draw_shield_bubble(int px, int py, uint8_t col, int min_y)
{
    static const uint8_t ring_offsets[20][2] = {
        /* 18x16 oval ring relatif terhadap (px - 2, py - 2) */
        {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}, {11, 0}, {12, 0},
        {2, 1}, {15, 1}, {1, 3}, {16, 3}, {0, 6}, {17, 6}, {0, 9}, {17, 9},
        {1, 12}, {16, 12}, {4, 14}, {13, 14}
    };
    int ox = px - 2;
    int oy = py - 2;
    for (int i = 0; i < 20; i++) {
        int rx = ox + ring_offsets[i][0];
        int ry = oy + ring_offsets[i][1];
        if (rx >= 0 && rx < SCREEN_W && ry >= min_y && ry < SCREEN_H - 1) {
            fb_pixel(rx, ry, col);
        }
    }
    /* Titik lengkung bawah tengah */
    for (int dx = 6; dx <= 11; dx++) {
        int rx = ox + dx;
        int ry = oy + 15;
        if (rx >= 0 && rx < SCREEN_W && ry >= min_y && ry < SCREEN_H - 1) {
            fb_pixel(rx, ry, col);
        }
    }
}

/* Peluru pemain bercahaya: mode 0 = single oval 3x6, mode 1 = twin laser 7x6 */
/* Gelombang kejut Nova Bomb (aman terhadap sprite karena hanya timpa/hapus warna unik) */
static void draw_shockwave_ring(int cx, int cy, int r_scale, int erase)
{
    for (int i = 0; i < 16; i++) {
        int px = cx + ((RING_DX[i] * r_scale) >> 4);
        int py = cy + ((RING_DY[i] * r_scale) >> 4);
        if (px < 1 || px >= SCREEN_W - 1 || py < HUD_H + 1 || py >= SCREEN_H - 2) continue;
        if (erase) {
            if (fb_get(px, py) == WAVE_COL_SHOCK) fb_pixel(px, py, COLOR_BLACK);
            if (fb_get(px + 1, py) == WAVE_COL_SHOCK) fb_pixel(px + 1, py, COLOR_BLACK);
        } else {
            if (fb_get(px, py) == COLOR_BLACK) fb_pixel(px, py, WAVE_COL_SHOCK);
            if (fb_get(px + 1, py) == COLOR_BLACK) fb_pixel(px + 1, py, WAVE_COL_SHOCK);
        }
    }
}

/* Peluru pemain bercahaya: twin = 0 (oval 3x6), twin = 1 (kembar 7x6) */
static void draw_player_laser(int x, int y, uint8_t glow_col, uint8_t twin)
{
    if (twin) {
        for (int dy = 0; dy < PBULLET_H; dy++) {
            int py = y + dy;
            if (py < HUD_H || py >= SCREEN_H - 1) continue;
            uint8_t core = (dy == 1 || dy == 2) ? PALETTE[1] : glow_col;
            /* Laser kiri */
            if (x >= 0 && x < SCREEN_W)         fb_pixel(x, py, glow_col);
            if (x + 1 >= 0 && x + 1 < SCREEN_W) fb_pixel(x + 1, py, core);
            /* Laser kanan */
            if (x + 5 >= 0 && x + 5 < SCREEN_W) fb_pixel(x + 5, py, core);
            if (x + 6 >= 0 && x + 6 < SCREEN_W) fb_pixel(x + 6, py, glow_col);
        }
        return;
    }

    for (int dy = 0; dy < PBULLET_H; dy++) {
        int py = y + dy;
        if (py < HUD_H || py >= SCREEN_H - 1) continue;
        uint8_t edge = (dy == 0 || dy == PBULLET_H - 1) ? 0 : glow_col;
        uint8_t mid  = (dy >= 1 && dy <= 3) ? PALETTE[1] : glow_col;
        if (edge && x >= 0 && x < SCREEN_W)         fb_pixel(x, py, edge);
        if (x + 1 >= 0 && x + 1 < SCREEN_W)         fb_pixel(x + 1, py, mid);
        if (edge && x + 2 >= 0 && x + 2 < SCREEN_W) fb_pixel(x + 2, py, edge);
    }
}

/* Peluru musuh berupa orb plasma bundar bercahaya 3x3 */
static void draw_enemy_orb(int x, int y, uint8_t rim_col, uint8_t core_col)
{
    for (int dy = 0; dy < EBULLET_SIZE; dy++) {
        int py = y + dy;
        if (py < HUD_H || py >= SCREEN_H - 1) continue;
        for (int dx = 0; dx < EBULLET_SIZE; dx++) {
            int px = x + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            if (dx == 1 && dy == 1) {
                fb_pixel(px, py, core_col);
            } else if (dx == 1 || dy == 1) {
                fb_pixel(px, py, rim_col);
            }
            if (dx == 1 && dy == 1)      fb_pixel(px, py, core_col);
            else if (dx == 1 || dy == 1) fb_pixel(px, py, rim_col);
        }
    }
}

/* Lencana Power-Up berbentuk Diamond 9x9 (ala example.png) */
/* Lencana Power-Up berbentuk Diamond 9x9 */
static void draw_powerup_diamond(int x, int y, uint8_t border_col, uint8_t fill_col, const char *ch)
{
    for (int row = 0; row < 9; row++) {
        int py = y + row;
        if (py < HUD_H || py >= SCREEN_H - 1) continue;
        int d = (row <= 4) ? row : (8 - row);
        int lx = x + 4 - d;
        int rx = x + 4 + d;
        for (int px = lx; px <= rx; px++) {
            if (px < 0 || px >= SCREEN_W) continue;
            uint8_t col = (px == lx || px == rx) ? border_col : fill_col;
            fb_pixel(px, py, col);
        }
    }
    fb_text(x + 3, y + 2, ch, PALETTE[1]);
}

/* ---- Struktur Data & State Machine -------------------------------------- */
typedef enum {
    ST_MENU,
    ST_PLAY,
    ST_PAUSE,
    ST_WAVECLEAR,
    ST_GAMEOVER
} state_t;

typedef enum {
    PWR_UP     = 0,
    PWR_RAPID  = 1,
    PWR_SHIELD = 2,
    PWR_LIFE   = 3
    PWR_LIFE   = 3,
    PWR_BOMB   = 4
} pwr_kind_t;

typedef struct {
    int x, y;
    int home_x, home_y;
    int dive_x_fp, dive_y_fp;
    int dive_vx_fp, dive_vy_fp;
    uint8_t alive;
    uint8_t type;       /* 0..2 sesuai baris */
    uint8_t hp;         /* 1 atau 2 (komandan berzirah) */
    uint8_t flash;      /* kilat putih saat kena tembak */
    uint8_t flash;
    uint8_t diving;     /* 0=formasi, 1=peringatan, 2=menukik, 3=kembali */
    uint8_t dive_timer;
} enemy_t;

typedef struct {
    int x_fp, y_fp;
    int vx_fp, vy_fp;
    uint8_t active;
    uint8_t glow_col;
    uint8_t rim_col;
    uint8_t twin;       /* 1 = twin laser 7px (2 dmg), 0 = single/spread 3px */
    uint8_t twin;
} bullet_t;

typedef struct {
    int x_fp, y_fp;
    int vx_fp, vy_fp;
    uint8_t life;
    uint8_t color;
} particle_t;

typedef struct {
    int x, y;
    uint8_t timer;
} boom_t;

typedef struct {
    int x, y;
    int val;
    uint8_t life;
    uint8_t color;
} popup_t;

typedef struct {
    int x, y_fp;
    uint8_t active;
    uint8_t kind;
} powerup_t;

typedef struct {
    int x;
    int y_fp;
    int vy_fp;
    uint8_t color;
} star_t;

typedef struct {
    int x_fp;
    int vx_fp;
    uint8_t active;
    int spawn_timer;
    int fire_timer;
} ufo_t;

typedef struct {
    int x_fp, y_fp;
    int vx_fp;
    int hp, max_hp;
    uint8_t active;
    uint8_t flash;
    int fire_timer;
    int radial_timer;
    int beam_cd;
    int beam_timer;     /* 60..26 = garis bidik, 25..1 = MEGA LASER */
    int beam_x;
    int dying_timer;
    int next_drop_hp;
} boss_t;

typedef struct {
    state_t state;
    int score;
    int hi_score;
    int wave;
    int difficulty;     /* 0 = MUDAH, 1 = NORMAL, 2 = SULIT */
    int ship_id;        /* 0 = VIPER, 1 = NOVA, 2 = TITAN */
    int win;
    int screen_ver;

    /* Efek layar, banner, & combo */
    /* Statistik untuk layar akhir */
    int kills;
    int max_combo;
    int next_bomb_score;

    /* Efek layar, banner, combo, & Nova Bomb */
    int border_flash;
    uint8_t border_col;
    int intro_timer;
    int combo;
    int combo_timer;
    int bomb_r;         /* >0 saat gelombang kejut Nova Bomb aktif */
    int bomb_cx, bomb_cy;
    int muzzle_timer;
    int dive_cd;

    /* Pemain */
    int player_x_fp;
    int player_y_fp;
    int player_dy;      /* -1 maju, 0 diam, +1 mundur (untuk panjang api pendorong) */
    int lives;
    int bombs;
    int weapon_lv;      /* 1 = Single, 2 = Twin Laser, 3 = Triple Spread */
    int shield_hp;      /* 0 = nonaktif, 1 = aktif (menahan 1 hit) */
    int shield_hp;      /* 0 = nonaktif, 1 = aktif */
    int fire_cd;
    int invuln_timer;
    int rapid_timer;

    /* Musuh formasi & Boss */
    enemy_t enemies[ENEMY_COUNT];
    int enemies_alive;
    int enemy_dir;
    int enemy_move_timer;
    int enemy_fire_timer;

    ufo_t  ufo;
    boss_t boss;

    /* Peluru, ledakan, popup, power-up, bintang */
    bullet_t  pbullets[MAX_PBULLETS];
    bullet_t  ebullets[MAX_EBULLETS];
    boom_t    booms[MAX_BOOMS];
    popup_t   popups[MAX_POPUPS];
    powerup_t powerups[MAX_POWERUPS];
    star_t    stars[MAX_STARS];
    /* Peluru, partikel percikan, ledakan, popup, power-up, bintang */
    bullet_t   pbullets[MAX_PBULLETS];
    bullet_t   ebullets[MAX_EBULLETS];
    particle_t parts[MAX_PARTS];
    boom_t     booms[MAX_BOOMS];
    popup_t    popups[MAX_POPUPS];
    powerup_t  powerups[MAX_POWERUPS];
    star_t     stars[MAX_STARS];

    /* Perisai bunker: HP 0 (hancur), 1 (retak), 2 (utuh) */
    uint8_t shields[SHIELD_COUNT][SHIELD_ROWS][SHIELD_COLS];
} game_t;

/* ---- Fungsi Bantu Internal ---------------------------------------------- */
static int aabb_overlap(int ax, int ay, int aw, int ah,
                        int bx, int by, int bw, int bh)
{
    return (ax < bx + bw) && (ax + aw > bx) &&
           (ay < by + bh) && (ay + ah > by);
}

static int rand_range(int limit)
{
    int r = (int)(rand16() & 255);
    while (r >= limit) r -= limit;
    return r;
}

static void init_stars(game_t *g)
{
    for (int i = 0; i < MAX_STARS; i++) {
        int layer = i & 3;
        g->stars[i].x = 2 + rand_range(SCREEN_W - 4);
        g->stars[i].y_fp = (HUD_H + 2 + rand_range(SCREEN_H - HUD_H - 4)) << 4;
        if (layer == 0) {
            g->stars[i].vy_fp = 10;
            g->stars[i].vy_fp = 11;
            g->stars[i].color = STAR_COL_BRIGHT;
        } else if (layer == 1) {
            g->stars[i].vy_fp = 5;
            g->stars[i].color = STAR_COL_MID;
        } else {
            g->stars[i].vy_fp = 2;
            g->stars[i].color = STAR_COL_DIM;
        }
    }
}

static void update_stars(game_t *g, int min_y)
static void update_stars(game_t *g, int min_y, int warp)
{
    for (int i = 0; i < MAX_STARS; i++) {
        g->stars[i].y_fp += g->stars[i].vy_fp;
        int vy = warp ? (g->stars[i].vy_fp << 2) : g->stars[i].vy_fp;
        g->stars[i].y_fp += vy;
        if ((g->stars[i].y_fp >> 4) >= SCREEN_H - 1) {
            g->stars[i].y_fp = min_y << 4;
            g->stars[i].x = 2 + rand_range(SCREEN_W - 4);
        }
    }
}

static void spawn_boom(game_t *g, int x, int y)
static void spawn_sparks(game_t *g, int cx, int cy, int count, uint8_t col)
{
    int spawned = 0;
    for (int i = 0; i < MAX_PARTS && spawned < count; i++) {
        if (g->parts[i].life == 0) {
            int dir = (int)(rand16() & 7);
            int spd = 1 + (int)(rand16() & 1);
            g->parts[i].x_fp = cx << 4;
            g->parts[i].y_fp = cy << 4;
            g->parts[i].vx_fp = (RAD_VX[dir] * spd) >> 1;
            g->parts[i].vy_fp = (RAD_VY[dir] * spd) >> 1;
            g->parts[i].life = (uint8_t)(10 + (rand16() & 7));
            g->parts[i].color = col;
            spawned++;
        }
    }
}

static void spawn_boom(game_t *g, int x, int y, uint8_t spark_col)
{
    spawn_sparks(g, x + 6, y + 6, 5, spark_col);
    for (int i = 0; i < MAX_BOOMS; i++) {
        if (g->booms[i].timer == 0) {
            if (x < 1) x = 1;
            if (x > SCREEN_W - 13) x = SCREEN_W - 13;
            if (y < HUD_H + 1) y = HUD_H + 1;
            if (y > SCREEN_H - 13) y = SCREEN_H - 13;
            g->booms[i].x = x;
            g->booms[i].y = y;
            g->booms[i].timer = 10;
            return;
        }
    }
}

static void spawn_popup(game_t *g, int x, int y, int val, uint8_t col)
{
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].life == 0) {
            if (x < PLAY_LEFT) x = PLAY_LEFT;
            if (x > SCREEN_W - 20) x = SCREEN_W - 20;
            if (y < HUD_H + 2) y = HUD_H + 2;
            g->popups[i].x = x;
            g->popups[i].y = y;
            g->popups[i].val = val;
            g->popups[i].life = 24;
            g->popups[i].life = 22;
            g->popups[i].color = col;
            return;
        }
    }
}

static void spawn_powerup(game_t *g, int x, int y, int force_kind)
{
    if (x < PLAY_LEFT + 2) x = PLAY_LEFT + 2;
    if (x > PLAY_RIGHT - 11) x = PLAY_RIGHT - 11;
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (!g->powerups[i].active) {
            uint8_t k;
            if (force_kind >= 0) {
                k = (uint8_t)force_kind;
            } else {
                uint16_t r = rand16() & 7;
                if (r < 3)      k = PWR_UP;
                else if (r < 5) k = PWR_RAPID;
                else if (r < 7) k = PWR_SHIELD;
                else            k = PWR_LIFE;
                uint16_t r = rand16() & 15;
                if (r < 5)       k = PWR_UP;
                else if (r < 9)  k = PWR_RAPID;
                else if (r < 12) k = PWR_SHIELD;
                else if (r < 14) k = PWR_BOMB;
                else             k = PWR_LIFE;
            }
            g->powerups[i].x = x;
            g->powerups[i].y_fp = y << 4;
            g->powerups[i].active = 1;
            g->powerups[i].kind = k;
            return;
        }
    }
}

static void init_shields(game_t *g)
{
    for (int s = 0; s < SHIELD_COUNT; s++) {
        for (int r = 0; r < SHIELD_ROWS; r++) {
            for (int c = 0; c < SHIELD_COLS; c++) {
                if (r == SHIELD_ROWS - 1 && (c == 2 || c == 3))
                    g->shields[s][r][c] = 0;
                else
                    g->shields[s][r][c] = 2;
            }
        }
    }
}

static void repair_shields(game_t *g)
{
    for (int s = 0; s < SHIELD_COUNT; s++) {
        for (int r = 0; r < SHIELD_ROWS; r++) {
            for (int c = 0; c < SHIELD_COLS; c++) {
                if (r == SHIELD_ROWS - 1 && (c == 2 || c == 3)) continue;
                if (g->shields[s][r][c] < 2) g->shields[s][r][c]++;
            }
        }
    }
}

static void clear_projectiles(game_t *g)
{
    for (int i = 0; i < MAX_PBULLETS; i++) g->pbullets[i].active = 0;
    for (int i = 0; i < MAX_EBULLETS; i++) g->ebullets[i].active = 0;
    for (int i = 0; i < MAX_PARTS; i++)    g->parts[i].life = 0;
    for (int i = 0; i < MAX_BOOMS; i++)    g->booms[i].timer = 0;
    for (int i = 0; i < MAX_POPUPS; i++)   g->popups[i].life = 0;
    for (int i = 0; i < MAX_POWERUPS; i++) g->powerups[i].active = 0;
    g->bomb_r = 0;
}

static void init_wave(game_t *g, int wave)
{
    static const int init_fire_cd[3] = { 65, 42, 24 };
    static const int boss_hp_tbl[3]  = { 44, 64, 84 };
    static const int init_fire_cd[3] = { 62, 40, 24 };
    static const int boss_hp_tbl[3]  = { 48, 68, 92 };

    g->wave = wave;
    g->intro_timer = 24;
    g->intro_timer = 26;
    g->fire_cd = 12;
    g->dive_cd = 150;
    clear_projectiles(g);

    if (wave == BOSS_WAVE) {
        g->enemies_alive = 0;
        for (int i = 0; i < ENEMY_COUNT; i++) g->enemies[i].alive = 0;
        g->ufo.active = 0;

        g->boss.active = 1;
        g->boss.x_fp = ((SCREEN_W - BOSS_W) >> 1) << 4;
        g->boss.y_fp = (HUD_H + 10 - 24) * 16; /* masuk turun saat intro */
        g->boss.y_fp = (HUD_H + 10 - 26) * 16;
        g->boss.vx_fp = (g->difficulty == 2) ? 16 : 12;
        g->boss.max_hp = boss_hp_tbl[g->difficulty];
        g->boss.hp = g->boss.max_hp;
        g->boss.flash = 0;
        g->boss.fire_timer = 35;
        g->boss.radial_timer = 95;
        g->boss.radial_timer = 90;
        g->boss.beam_cd = 160;
        g->boss.beam_timer = 0;
        g->boss.beam_x = 80;
        g->boss.dying_timer = 0;
        g->boss.next_drop_hp = g->boss.max_hp - (g->boss.max_hp >> 2);
        return;
    }

    g->boss.active = 0;
    g->boss.dying_timer = 0;
    g->boss.beam_timer = 0;
    g->enemies_alive = ENEMY_COUNT;
    g->enemy_dir = 1;
    g->enemy_move_timer = 0;
    g->enemy_fire_timer = init_fire_cd[g->difficulty];

    int start_y = 26 + ((wave - 1) << 1) - 24; /* fly-in dari atas */
    int start_y = 26 + ((wave - 1) << 1) - 26;
    int idx = 0;
    for (int r = 0; r < ENEMY_ROWS; r++) {
        for (int c = 0; c < ENEMY_COLS; c++) {
            uint8_t hp = 1;
            if (g->difficulty == 0) {
                if (r == 0 && wave >= 3) hp = 2;
            } else if (g->difficulty == 1) {
                if (r == 0 && wave >= 2) hp = 2;
            } else {
                if (r == 0 || (r == 1 && wave >= 3)) hp = 2;
            }

            g->enemies[idx].x     = 19 + (c << 4) + c; /* jarak 17 px antar kolom */
            g->enemies[idx].y     = start_y + r * ENEMY_SPACING_Y;
            g->enemies[idx].alive = 1;
            g->enemies[idx].type  = (uint8_t)r;
            g->enemies[idx].hp    = hp;
            g->enemies[idx].flash = 0;
            g->enemies[idx].x      = 19 + (c << 4) + c;
            g->enemies[idx].y      = start_y + r * ENEMY_SPACING_Y;
            g->enemies[idx].home_x = g->enemies[idx].x;
            g->enemies[idx].home_y = g->enemies[idx].y + 26;
            g->enemies[idx].alive  = 1;
            g->enemies[idx].type   = (uint8_t)r;
            g->enemies[idx].hp     = hp;
            g->enemies[idx].flash  = 0;
            g->enemies[idx].diving = 0;
            g->enemies[idx].dive_timer = 0;
            idx++;
        }
    }

    g->ufo.active = 0;
    g->ufo.spawn_timer = 220 + (int)(rand16() & 127);
    g->ufo.fire_timer = 60;
    g->ufo.spawn_timer = 210 + (int)(rand16() & 127);
    g->ufo.fire_timer = 55;
}

static void start_new_game(game_t *g)
{
    static const int start_lives[3] = { 4, 3, 2 };

    g->score = 0;
    g->win = 0;
    g->lives = start_lives[g->difficulty];
    g->kills = 0;
    g->max_combo = 0;
    g->next_bomb_score = 1000;
    g->lives = start_lives[g->difficulty] + ((g->ship_id == 2) ? 1 : 0);
    if (g->lives > PLAYER_MAXLIVES) g->lives = PLAYER_MAXLIVES;
    g->bombs = (g->difficulty == 2) ? 1 : 2;
    g->weapon_lv = 1;
    g->shield_hp = 0;
    g->shield_hp = (g->ship_id == 2) ? 1 : 0; /* TITAN mulai dengan Shield aktif */
    g->player_x_fp = ((SCREEN_W - PLAYER_W) >> 1) << 4;
    g->player_y_fp = PLAYER_BASE_Y << 4;
    g->player_dy = 0;
    g->invuln_timer = 35;
    g->rapid_timer = 0;
    g->muzzle_timer = 0;
    g->combo = 0;
    g->combo_timer = 0;
    g->border_flash = 0;
    init_shields(g);
    init_wave(g, 1);
    g->state = ST_PLAY;
    g->screen_ver++;
}

static int calc_enemy_interval(const game_t *g)
{
    static const int base_int[3] = { 24, 16, 10 };
    static const int base_int[3] = { 23, 15, 10 };
    static const int min_int[3]  = { 5,  3,  2  };

    int base = base_int[g->difficulty] - ((g->wave - 1) << 2);
    int bonus_slow = g->enemies_alive >> 2;
    int interval = base + bonus_slow;
    if (interval < min_int[g->difficulty]) interval = min_int[g->difficulty];
    return interval;
}

static int hit_shield(game_t *g, int bx, int by, int bw, int bh)
{
    for (int s = 0; s < SHIELD_COUNT; s++) {
        int sx = shield_x_pos[s];
        if (!aabb_overlap(bx, by, bw, bh,
                          sx, SHIELD_Y,
                          SHIELD_COLS * SHIELD_CW,
                          SHIELD_ROWS * SHIELD_CH)) {
            continue;
        }
        for (int r = 0; r < SHIELD_ROWS; r++) {
            for (int c = 0; c < SHIELD_COLS; c++) {
                if (g->shields[s][r][c] == 0) continue;
                int cx = sx + c * SHIELD_CW;
                int cy = SHIELD_Y + r * SHIELD_CH;
                if (aabb_overlap(bx, by, bw, bh, cx, cy, SHIELD_CW, SHIELD_CH)) {
                    g->shields[s][r][c]--;
                    spawn_sparks(g, cx + 1, cy + 1, 2, PART_COL_CYAN);
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void spawn_ebullet_vec(game_t *g, int x, int y, int vx_fp, int vy_fp,
                              uint8_t rim_col, uint8_t core_col)
{
    for (int i = 0; i < MAX_EBULLETS; i++) {
        if (!g->ebullets[i].active) {
            g->ebullets[i].x_fp = x << 4;
            g->ebullets[i].y_fp = y << 4;
            g->ebullets[i].vx_fp = vx_fp;
            g->ebullets[i].vy_fp = vy_fp;
            g->ebullets[i].active = 1;
            g->ebullets[i].rim_col = rim_col;
            g->ebullets[i].glow_col = core_col;
            g->ebullets[i].twin = 0;
            return;
        }
    }
}

static void spawn_radial_burst(game_t *g, int cx, int cy, int count, int start_idx)
{
    for (int k = 0; k < count; k++) {
        int dir = (start_idx + k) & 7;
        spawn_ebullet_vec(g, cx, cy, RAD_VX[dir], RAD_VY[dir],
                          PALETTE[6], PALETTE[7]);
    }
}

static void add_score(game_t *g, int base_pts, int x, int y, uint8_t col)
{
    int pts = base_pts;
    if (g->combo >= 8)      pts = base_pts << 2;
    else if (g->combo >= 5) pts = (base_pts << 1) + base_pts;
    else if (g->combo >= 2) pts = base_pts << 1;

    g->score += pts;
    if (g->score > g->hi_score) g->hi_score = g->score;
    if (g->combo > g->max_combo) g->max_combo = g->combo;
    if (g->score >= g->next_bomb_score) {
        g->next_bomb_score += 1000;
        if (g->bombs < PLAYER_MAXBOMBS) g->bombs++;
    }
    spawn_popup(g, x, y, pts, col);
}

static void trigger_nova_bomb(game_t *g)
{
    if (g->bombs <= 0 || g->bomb_r > 0 || g->intro_timer > 0) return;

    g->bombs--;
    g->bomb_cx = (g->player_x_fp >> 4) + (PLAYER_W >> 1);
    g->bomb_cy = (g->player_y_fp >> 4) + (PLAYER_H >> 1);
    g->bomb_r = 4;
    g->border_flash = 16;
    g->border_col = PALETTE[8];
    g->invuln_timer = (g->invuln_timer < 40) ? 40 : g->invuln_timer;

    /* Bullet Cancel: hapus semua peluru musuh & ubah jadi percikan + poin */
    int cleared = 0;
    for (int i = 0; i < MAX_EBULLETS; i++) {
        if (g->ebullets[i].active) {
            spawn_sparks(g, g->ebullets[i].x_fp >> 4, g->ebullets[i].y_fp >> 4,
                         2, PART_COL_CYAN);
            g->ebullets[i].active = 0;
            cleared++;
        }
    }
    if (cleared > 0) {
        add_score(g, cleared * 5, g->bomb_cx - 6, g->bomb_cy - 10, COLOR_CYAN);
    }

    /* Damage area ke musuh formasi / UFO / Boss */
    if (g->ufo.active) {
        int ux = g->ufo.x_fp >> 4;
        g->ufo.active = 0;
        g->ufo.spawn_timer = 300;
        spawn_boom(g, ux, UFO_Y, PART_COL_FIRE);
        add_score(g, 100, ux, UFO_Y + 2, COL_GOLD);
    }

    if (g->boss.active) {
        g->boss.hp -= 10;
        g->boss.flash = 8;
        g->boss.beam_timer = 0;
        spawn_boom(g, (g->boss.x_fp >> 4) + 6, (g->boss.y_fp >> 4) + 2, PART_COL_CYAN);
        if (g->boss.hp <= 0) {
            g->boss.hp = 0;
            g->boss.active = 0;
            g->boss.dying_timer = 45;
            add_score(g, 500, (g->boss.x_fp >> 4) + 4, (g->boss.y_fp >> 4) + 4, COL_GOLD);
        }
        return;
    }

    for (int e = 0; e < ENEMY_COUNT; e++) {
        if (!g->enemies[e].alive) continue;
        if (g->enemies[e].hp > 1) {
            g->enemies[e].hp--;
            g->enemies[e].flash = 8;
        } else if (g->enemies[e].diving || (e & 1) == 0) {
            g->enemies[e].alive = 0;
            g->enemies_alive--;
            g->kills++;
            spawn_boom(g, g->enemies[e].x, g->enemies[e].y - 1, PART_COL_CYAN);
            g->score += enemy_points[g->enemies[e].type];
            if (g->score > g->hi_score) g->hi_score = g->score;
        } else {
            g->enemies[e].flash = 8;
        }
    }
}

static void spawn_player_bullet(game_t *g)
{
    int px = g->player_x_fp >> 4;
    int py = (g->player_y_fp >> 4) - PBULLET_H;
    int cd = (g->rapid_timer > 0) ? 5 : 9;
    int base_cd = ship_fire_cd[g->ship_id];
    int cd = (g->rapid_timer > 0) ? (base_cd - 3) : base_cd;
    uint8_t lcol = PALETTE[ship_laser_col[g->ship_id]];

    if (g->weapon_lv >= 3) {
        static const int8_t spread_vx[3] = { -7, 0, 7 };
        int fired = 0;
        for (int i = 0; i < MAX_PBULLETS && fired < 3; i++) {
            if (!g->pbullets[i].active) {
                g->pbullets[i].x_fp = (px + 5) << 4;
                g->pbullets[i].y_fp = py << 4;
                g->pbullets[i].vx_fp = spread_vx[fired];
                g->pbullets[i].vy_fp = -48;
                g->pbullets[i].vy_fp = -50;
                g->pbullets[i].active = 1;
                g->pbullets[i].glow_col = PALETTE[8];
                g->pbullets[i].twin = 0;
                fired++;
            }
        }
        if (fired > 0) g->fire_cd = cd + 2;
        if (fired > 0) {
            g->fire_cd = cd + 2;
            g->muzzle_timer = 3;
        }
        return;
    }

    for (int i = 0; i < MAX_PBULLETS; i++) {
        if (!g->pbullets[i].active) {
            if (g->weapon_lv == 2) {
                /* Twin parallel plasma laser (lebar 7 px, 2 damage) */
                g->pbullets[i].x_fp = (px + 3) << 4;
                g->pbullets[i].twin = 1;
                g->pbullets[i].glow_col = PALETTE[12];
                g->pbullets[i].glow_col = lcol;
            } else {
                g->pbullets[i].x_fp = (px + 5) << 4;
                g->pbullets[i].twin = 0;
                g->pbullets[i].glow_col = (g->rapid_timer > 0) ? PALETTE[8] : PALETTE[12];
                g->pbullets[i].glow_col = (g->rapid_timer > 0) ? PALETTE[8] : lcol;
            }
            g->pbullets[i].y_fp = py << 4;
            g->pbullets[i].vx_fp = 0;
            g->pbullets[i].vy_fp = -48;
            g->pbullets[i].vy_fp = -50;
            g->pbullets[i].active = 1;
            g->fire_cd = cd;
            g->muzzle_timer = 3;
            return;
        }
    }
}

static void spawn_enemy_bullet(game_t *g)
{
    static const int base_vy[3] = { 16, 22, 28 };
    int vy = base_vy[g->difficulty] + (g->wave << 2);
    int start_col = (int)(rand16() & 7);
    if (start_col >= ENEMY_COLS) start_col -= ENEMY_COLS;

    for (int step = 0; step < ENEMY_COLS; step++) {
        int col = start_col + step;
        if (col >= ENEMY_COLS) col -= ENEMY_COLS;

        for (int r = ENEMY_ROWS - 1; r >= 0; r--) {
            int idx = r * ENEMY_COLS + col;
            if (g->enemies[idx].alive) {
            if (g->enemies[idx].alive && g->enemies[idx].diving == 0) {
                int ex = g->enemies[idx].x;
                int ey = g->enemies[idx].y + ENEMY_H;
                if (g->enemies[idx].type == 0) {
                    /* Magenta Cruiser: tembakan orb merah kembar paralel */
                    spawn_ebullet_vec(g, ex + 2, ey, 0, vy, PALETTE[4], PALETTE[1]);
                    spawn_ebullet_vec(g, ex + 9, ey, 0, vy, PALETTE[4], PALETTE[1]);
                } else {
                    uint8_t rim = (g->enemies[idx].type == 1) ? PALETTE[6] : PALETTE[11];
                    spawn_ebullet_vec(g, ex + 5, ey, 0, vy, rim, PALETTE[7]);
                }
                return;
            }
        }
    }
}

static void add_score(game_t *g, int base_pts, int x, int y, uint8_t col)
{
    int pts = base_pts;
    if (g->combo >= 8)      pts = base_pts << 2;              /* x4 */
    else if (g->combo >= 5) pts = (base_pts << 1) + base_pts; /* x3 */
    else if (g->combo >= 2) pts = base_pts << 1;              /* x2 */

    g->score += pts;
    if (g->score > g->hi_score) g->hi_score = g->score;
    spawn_popup(g, x, y, pts, col);
}

static void damage_player(game_t *g, int px, int py)
{
    if (g->invuln_timer > 0) return;

    if (g->shield_hp > 0) {
        g->shield_hp--;
        g->invuln_timer = 45;
        g->border_flash = 8;
        g->border_col = PALETTE[8];
        spawn_sparks(g, px + 7, py + 6, 8, PART_COL_CYAN);
        return;
    }

    g->lives--;
    if (g->weapon_lv > 1) g->weapon_lv--;
    g->combo = 0;
    g->combo_timer = 0;
    g->invuln_timer = 75;
    g->border_flash = 12;
    g->border_flash = 14;
    g->border_col = PALETTE[4];
    spawn_boom(g, px + 1, py);
    spawn_boom(g, px + 1, py, PART_COL_FIRE);
    if (g->lives <= 0) {
        g->win = 0;
        g->state = ST_GAMEOVER;
        g->screen_ver++;
    }
}

/* ---- 4 Fungsi Utama Game (Sesuai Kerangka Jobsheet Langkah 6) ----------- */

static void game_init(game_t *g)
{
    g->state       = ST_MENU;
    g->score       = 0;
    g->hi_score    = 0;
    g->wave        = 1;
    g->difficulty  = 1;
    g->ship_id     = 0;
    g->win         = 0;
    g->screen_ver  = 1;
    g->lives       = PLAYER_LIVES;
    g->kills       = 0;
    g->max_combo   = 0;
    g->lives       = 3;
    g->bombs       = 2;
    g->weapon_lv   = 1;
    g->shield_hp   = 0;
    g->player_x_fp = ((SCREEN_W - PLAYER_W) >> 1) << 4;
    g->player_y_fp = PLAYER_BASE_Y << 4;
    init_stars(g);
}

static void game_input(game_t *g)
{
    if (g->state == ST_MENU) {
        if (key_pressed(KEY_UP) || key_pressed(KEY_W)) {
            if (g->difficulty > 0) g->difficulty--;
        }
        if (key_pressed(KEY_DOWN) || key_pressed(KEY_S)) {
            if (g->difficulty < 2) g->difficulty++;
        }
        if (key_pressed(KEY_LEFT) || key_pressed(KEY_A)) {
            g->ship_id = (g->ship_id == 0) ? 2 : (g->ship_id - 1);
        }
        if (key_pressed(KEY_RIGHT) || key_pressed(KEY_D)) {
            g->ship_id = (g->ship_id == 2) ? 0 : (g->ship_id + 1);
        }
        if (key_pressed(KEY_ENTER) || key_pressed(KEY_SPACE)) {
            start_new_game(g);
        }
        return;
    }

    if (g->state == ST_PAUSE) {
        if (key_pressed(KEY_P) || key_pressed(KEY_ENTER)) {
            g->state = ST_PLAY;
            g->screen_ver++;
        } else if (key_pressed(KEY_ESC)) {
            g->state = ST_MENU;
            g->screen_ver++;
        }
        return;
    }

    if (g->state == ST_WAVECLEAR) {
        if (key_pressed(KEY_ENTER) || key_pressed(KEY_SPACE)) {
            init_wave(g, g->wave + 1);
            g->state = ST_PLAY;
            g->screen_ver++;
        }
        return;
    }

    if (g->state == ST_GAMEOVER) {
        if (key_pressed(KEY_ENTER) || key_pressed(KEY_SPACE)) {
            start_new_game(g);
        } else if (key_pressed(KEY_ESC)) {
            g->state = ST_MENU;
            g->screen_ver++;
        }
        return;
    }

    /* ST_PLAY */
    if (key_pressed(KEY_P)) {
        g->state = ST_PAUSE;
        g->screen_ver++;
        return;
    }

    if (g->boss.dying_timer > 0) return;

    int spx = ship_speed_x[g->ship_id];
    int spy = ship_speed_y[g->ship_id];

    if (key_down(KEY_LEFT) || key_down(KEY_A)) {
        g->player_x_fp -= PLAYER_SPEED_X;
        g->player_x_fp -= spx;
        if (g->player_x_fp < (PLAY_LEFT << 4))
            g->player_x_fp = PLAY_LEFT << 4;
    }
    if (key_down(KEY_RIGHT) || key_down(KEY_D)) {
        g->player_x_fp += PLAYER_SPEED_X;
        g->player_x_fp += spx;
        if (g->player_x_fp > ((PLAY_RIGHT - PLAYER_W) << 4))
            g->player_x_fp = (PLAY_RIGHT - PLAYER_W) << 4;
    }
    g->player_dy = 0;
    if (key_down(KEY_UP) || key_down(KEY_W)) {
        g->player_y_fp -= PLAYER_SPEED_Y;
        g->player_y_fp -= spy;
        g->player_dy = -1;
        if (g->player_y_fp < (PLAYER_MIN_Y << 4))
            g->player_y_fp = PLAYER_MIN_Y << 4;
    }
    if (key_down(KEY_DOWN) || key_down(KEY_S)) {
        g->player_y_fp += PLAYER_SPEED_Y;
        g->player_y_fp += spy;
        g->player_dy = 1;
        if (g->player_y_fp > (PLAYER_MAX_Y << 4))
            g->player_y_fp = PLAYER_MAX_Y << 4;
    }
    if (key_down(KEY_SPACE) && g->fire_cd == 0) {
        spawn_player_bullet(g);
    }
    if (key_pressed(KEY_X) || key_pressed(KEY_B) ||
        key_pressed(KEY_LSHIFT) || key_pressed(KEY_RSHIFT)) {
        trigger_nova_bomb(g);
    }
}

static void update_boss(game_t *g, int px, int py)
{
    if (g->boss.dying_timer > 0) {
        g->boss.dying_timer--;
        if ((g->boss.dying_timer & 7) == 0) {
            int bx = (g->boss.x_fp >> 4) + (int)(rand16() & 15);
            int by = (g->boss.y_fp >> 4) + (int)(rand16() & 7);
            spawn_boom(g, bx, by);
            spawn_boom(g, bx, by, PART_COL_FIRE);
            g->border_flash = 4;
            g->border_col = PALETTE[7];
        }
        if (g->boss.dying_timer == 0) {
            g->win = 1;
            g->state = ST_GAMEOVER;
            g->screen_ver++;
        }
        return;
    }

    if (g->boss.flash > 0) g->boss.flash--;

    /* Gerakan menyapu kiri-kanan, lebih cepat saat HP < 50% */
    int enraged = (g->boss.hp <= (g->boss.max_hp >> 1));
    int step = enraged ? (g->boss.vx_fp + (g->boss.vx_fp >> 1)) : g->boss.vx_fp;
    g->boss.x_fp += step;
    int bx = g->boss.x_fp >> 4;
    if (bx <= PLAY_LEFT + 2) {
        g->boss.x_fp = (PLAY_LEFT + 2) << 4;
        if (g->boss.vx_fp < 0) g->boss.vx_fp = -g->boss.vx_fp;
    } else if (bx + BOSS_W >= PLAY_RIGHT - 2) {
        g->boss.x_fp = (PLAY_RIGHT - 2 - BOSS_W) << 4;
        if (g->boss.vx_fp > 0) g->boss.vx_fp = -g->boss.vx_fp;

    /* Mega Plasma Beam (Fase 2 / Enraged) */
    if (g->boss.beam_timer > 0) {
        g->boss.beam_timer--;
        int cur_by = (g->boss.y_fp >> 4) + BOSS_H;
        if (g->boss.beam_timer <= 25) {
            /* Laser aktif: hancurkan perisai & lukai pemain di jalurnya */
            hit_shield(g, g->boss.beam_x - 5, cur_by, 10, SCREEN_H - cur_by);
            if (aabb_overlap(g->boss.beam_x - 4, cur_by, 8, SCREEN_H - cur_by,
                             px + 2, py + 2, PLAYER_W - 4, PLAYER_H - 4)) {
                damage_player(g, px, py);
                if (g->state != ST_PLAY) return;
            }
        }
    } else {
        /* Gerakan menyapu kiri-kanan (berhenti saat menembakkan Mega Beam) */
        int step = enraged ? (g->boss.vx_fp + (g->boss.vx_fp >> 1)) : g->boss.vx_fp;
        g->boss.x_fp += step;
        int bx = g->boss.x_fp >> 4;
        if (bx <= PLAY_LEFT + 2) {
            g->boss.x_fp = (PLAY_LEFT + 2) << 4;
            if (g->boss.vx_fp < 0) g->boss.vx_fp = -g->boss.vx_fp;
        } else if (bx + BOSS_W >= PLAY_RIGHT - 2) {
            g->boss.x_fp = (PLAY_RIGHT - 2 - BOSS_W) << 4;
            if (g->boss.vx_fp > 0) g->boss.vx_fp = -g->boss.vx_fp;
        }

        if (enraged) {
            if (g->boss.beam_cd > 0) {
                g->boss.beam_cd--;
            } else {
                g->boss.beam_timer = 58;
                g->boss.beam_x = (g->boss.x_fp >> 4) + (BOSS_W >> 1);
                g->boss.beam_cd = 175;
            }
        }
    }

    /* Gerak vertikal halus */
    /* Gerak vertikal sinusoidal ringan */
    int phase = (int)(frame_count() & 63);
    int dy_off = (phase < 32) ? (phase >> 3) : ((63 - phase) >> 3);
    g->boss.y_fp = (HUD_H + 10 + dy_off) << 4;

    /* Tembakan Twin Red Plasma dari 2 meriam depan */
    if (g->boss.fire_timer > 0) {
        g->boss.fire_timer--;
    } else {
        int cur_bx = g->boss.x_fp >> 4;
        int cur_by = (g->boss.y_fp >> 4) + BOSS_H;
        int vy = enraged ? 28 : 22;
        spawn_ebullet_vec(g, cur_bx + 8,  cur_by, 0, vy, PALETTE[4], PALETTE[1]);
        spawn_ebullet_vec(g, cur_bx + 15, cur_by, 0, vy, PALETTE[4], PALETTE[1]);
        g->boss.fire_timer = enraged ? 28 : 42;
    }
    /* Tembakan Twin Red Plasma */
    if (g->boss.beam_timer == 0) {
        if (g->boss.fire_timer > 0) {
            g->boss.fire_timer--;
        } else {
            int cur_bx = g->boss.x_fp >> 4;
            int cur_by = (g->boss.y_fp >> 4) + BOSS_H;
            int vy = enraged ? 28 : 22;
            spawn_ebullet_vec(g, cur_bx + 8,  cur_by, 0, vy, PALETTE[4], PALETTE[1]);
            spawn_ebullet_vec(g, cur_bx + 15, cur_by, 0, vy, PALETTE[4], PALETTE[1]);
            g->boss.fire_timer = enraged ? 28 : 42;
        }

    /* Tembakan Radial Burst dari inti hijau Boss */
    if (g->boss.radial_timer > 0) {
        g->boss.radial_timer--;
    } else {
        int cx = (g->boss.x_fp >> 4) + (BOSS_W >> 1) - 1;
        int cy = (g->boss.y_fp >> 4) + 9;
        spawn_radial_burst(g, cx, cy, enraged ? 8 : 5, enraged ? 0 : 7);
        g->boss.radial_timer = enraged ? 72 : 105;
        if (g->boss.radial_timer > 0) {
            g->boss.radial_timer--;
        } else {
            int cx = (g->boss.x_fp >> 4) + (BOSS_W >> 1) - 1;
            int cy = (g->boss.y_fp >> 4) + 9;
            spawn_radial_burst(g, cx, cy, enraged ? 8 : 5, enraged ? 0 : 7);
            g->boss.radial_timer = enraged ? 75 : 105;
        }
    }

    /* Cek tabrakan peluru pemain dengan Boss */
    int cur_bx = g->boss.x_fp >> 4;
    int cur_by = g->boss.y_fp >> 4;
    for (int i = 0; i < MAX_PBULLETS; i++) {
        if (!g->pbullets[i].active) continue;
        int pbx = g->pbullets[i].x_fp >> 4;
        int pby = g->pbullets[i].y_fp >> 4;
        int pbw = g->pbullets[i].twin ? 7 : 3;
        if (aabb_overlap(pbx, pby, pbw, PBULLET_H, cur_bx, cur_by, BOSS_W, BOSS_H)) {
            int dmg = g->pbullets[i].twin ? 2 : 1;
            if (g->ship_id == 2) dmg++; /* TITAN bonus firepower ke Boss */
            g->pbullets[i].active = 0;
            g->boss.hp -= dmg;
            g->boss.flash = 4;
            g->combo++;
            g->combo_timer = 110;
            spawn_sparks(g, pbx + 1, pby, 3, PART_COL_MAG);

            if (g->boss.hp <= g->boss.next_drop_hp && g->boss.next_drop_hp > 0) {
                spawn_powerup(g, cur_bx + (BOSS_W >> 1) - 4, cur_by + BOSS_H, -1);
                g->boss.next_drop_hp -= (g->boss.max_hp >> 2);
            }

            if (g->boss.hp <= 0) {
                g->boss.hp = 0;
                g->boss.active = 0;
                g->boss.beam_timer = 0;
                g->boss.dying_timer = 45;
                g->kills++;
                add_score(g, 500, cur_bx + 4, cur_by + 4, COL_GOLD);
                spawn_boom(g, cur_bx + 6, cur_by + 2);
                spawn_boom(g, cur_bx + 6, cur_by + 2, PART_COL_FIRE);
                return;
            }
        }
    }
}

    (void)px;
    (void)py;
static void update_divers(game_t *g, int px, int py)
{
    int any_diving = 0;
    for (int e = 0; e < ENEMY_COUNT; e++) {
        enemy_t *en = &g->enemies[e];
        if (!en->alive || en->diving == 0) continue;
        any_diving = 1;

        if (en->diving == 1) {
            /* Fase peringatan berkedip sebelum menukik */
            en->flash = (uint8_t)((en->dive_timer & 2) ? 2 : 0);
            if (en->dive_timer > 0) {
                en->dive_timer--;
            } else {
                en->diving = 2;
                en->dive_x_fp = en->x << 4;
                en->dive_y_fp = en->y << 4;
                en->dive_vx_fp = (px > en->x) ? 14 : -14;
                en->dive_vy_fp = 22 + (g->difficulty << 2);
                en->dive_timer = 26;
            }
        } else if (en->diving == 2) {
            /* Menukik ke arah pemain */
            en->dive_x_fp += en->dive_vx_fp;
            en->dive_y_fp += en->dive_vy_fp;
            en->x = en->dive_x_fp >> 4;
            en->y = en->dive_y_fp >> 4;

            if (en->x < PLAY_LEFT) { en->x = PLAY_LEFT; en->dive_vx_fp = -en->dive_vx_fp; }
            if (en->x > PLAY_RIGHT - 14) { en->x = PLAY_RIGHT - 14; en->dive_vx_fp = -en->dive_vx_fp; }

            if (en->dive_timer > 0) {
                en->dive_timer--;
                if (en->dive_timer == 0) {
                    spawn_ebullet_vec(g, en->x + 5, en->y + ENEMY_H, 0, 26, PALETTE[4], PALETTE[7]);
                }
            }

            /* Tabrakan langsung dengan pemain */
            if (aabb_overlap(en->x, en->y, enemy_widths[en->type], ENEMY_H,
                             px + 2, py + 2, PLAYER_W - 4, PLAYER_H - 4)) {
                en->alive = 0;
                g->enemies_alive--;
                spawn_boom(g, en->x, en->y, PART_COL_FIRE);
                damage_player(g, px, py);
                return;
            }

            /* Jika lolos ke bawah layar, masuk kembali dari atas menuju slot formasi */
            if (en->y >= SCREEN_H - 12) {
                en->diving = 3;
                en->x = en->home_x;
                en->y = HUD_H + 1;
            }
        } else if (en->diving == 3) {
            /* Meluncur mulus kembali ke posisi formasi */
            if (en->x < en->home_x) en->x += 2;
            else if (en->x > en->home_x) en->x -= 2;
            if (en->y < en->home_y) en->y += 2;
            else {
                en->x = en->home_x;
                en->y = en->home_y;
                en->diving = 0;
            }
        }
    }

    /* Pilih 1 musuh secara berkala untuk melakukan Dive Attack */
    if (!any_diving && g->enemies_alive >= 4) {
        if (g->dive_cd > 0) {
            g->dive_cd--;
        } else {
            int start = (int)(rand16() & 15);
            if (start >= ENEMY_COUNT) start -= ENEMY_COUNT;
            for (int step = 0; step < ENEMY_COUNT; step++) {
                int idx = start + step;
                if (idx >= ENEMY_COUNT) idx -= ENEMY_COUNT;
                if (g->enemies[idx].alive && g->enemies[idx].type < 2) {
                    g->enemies[idx].diving = 1;
                    g->enemies[idx].dive_timer = 22;
                    g->dive_cd = 175 - (g->difficulty * 30);
                    break;
                }
            }
        }
    }
}

static void game_update(game_t *g)
{
    if (g->state == ST_MENU) {
        update_stars(g, 2);
        update_stars(g, 2, 0);
        return;
    }
    if (g->state != ST_PLAY) return;

    update_stars(g, HUD_H + 2);
    update_stars(g, HUD_H + 2, g->intro_timer > 0);

    if (g->fire_cd > 0)      g->fire_cd--;
    if (g->invuln_timer > 0) g->invuln_timer--;
    if (g->rapid_timer > 0)  g->rapid_timer--;
    if (g->border_flash > 0) g->border_flash--;
    if (g->muzzle_timer > 0) g->muzzle_timer--;
    if (g->combo_timer > 0) {
        g->combo_timer--;
        if (g->combo_timer == 0) g->combo = 0;
    }

    if (g->bomb_r > 0) {
        g->bomb_r += 7;
        if (g->bomb_r > 120) g->bomb_r = 0;
    }

    int px = g->player_x_fp >> 4;
    int py = g->player_y_fp >> 4;

    /* 1. Perbarui animasi ledakan & popup skor */
    /* 1. Perbarui partikel percikan, ledakan, & popup skor */
    for (int i = 0; i < MAX_PARTS; i++) {
        if (g->parts[i].life > 0) {
            g->parts[i].life--;
            g->parts[i].x_fp += g->parts[i].vx_fp;
            g->parts[i].y_fp += g->parts[i].vy_fp;
        }
    }
    for (int i = 0; i < MAX_BOOMS; i++) {
        if (g->booms[i].timer > 0) g->booms[i].timer--;
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].life > 0) {
            g->popups[i].life--;
            if ((g->popups[i].life & 3) == 0 && g->popups[i].y > HUD_H + 2)
                g->popups[i].y--;
        }
    }

    /* Fase Squadron Fly-In di awal tiap gelombang */
    /* Fase Warp Fly-In di awal tiap gelombang */
    if (g->intro_timer > 0) {
        g->intro_timer--;
        if (g->wave == BOSS_WAVE) {
            g->boss.y_fp += 16;
        } else {
            for (int e = 0; e < ENEMY_COUNT; e++) {
                if (g->enemies[e].alive) g->enemies[e].y++;
            }
        }
        return;
    }

    /* 2. Perbarui Power-Up Diamond jatuh */
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (!g->powerups[i].active) continue;
        g->powerups[i].y_fp += 11;
        int pwy = g->powerups[i].y_fp >> 4;
        if (pwy >= SCREEN_H - 9) {
            g->powerups[i].active = 0;
            continue;
        }
        if (aabb_overlap(g->powerups[i].x, pwy, 9, 9,
                         px, py, PLAYER_W, PLAYER_H)) {
            uint8_t k = g->powerups[i].kind;
            g->powerups[i].active = 0;
            g->border_flash = 8;
            g->border_col = PALETTE[8];
            spawn_sparks(g, px + 7, py + 4, 6, PART_COL_CYAN);
            if (k == PWR_UP) {
                if (g->weapon_lv < 3) {
                    g->weapon_lv++;
                    spawn_popup(g, px, py - 6, g->weapon_lv, PALETTE[8]);
                } else {
                    add_score(g, 100, px, py - 6, COL_GOLD);
                }
            } else if (k == PWR_RAPID) {
                g->rapid_timer = 360;
            } else if (k == PWR_SHIELD) {
                g->shield_hp = 1;
                repair_shields(g);
            } else if (k == PWR_BOMB) {
                if (g->bombs < PLAYER_MAXBOMBS) g->bombs++;
                else add_score(g, 75, px, py - 6, COLOR_CYAN);
            } else if (k == PWR_LIFE) {
                if (g->lives < PLAYER_MAXLIVES) g->lives++;
                else add_score(g, 50, px, py - 6, COLOR_GREEN);
            }
        }
    }

    /* 3. Perbarui peluru pemain (maks 3 aktif) */
    for (int i = 0; i < MAX_PBULLETS; i++) {
        if (!g->pbullets[i].active) continue;
        g->pbullets[i].x_fp += g->pbullets[i].vx_fp;
        g->pbullets[i].y_fp += g->pbullets[i].vy_fp;
        int bx = g->pbullets[i].x_fp >> 4;
        int by = g->pbullets[i].y_fp >> 4;
        int bw = g->pbullets[i].twin ? 7 : 3;

        if (by <= HUD_H + 1 || bx < PLAY_LEFT || bx + bw > PLAY_RIGHT) {
            g->pbullets[i].active = 0;
            continue;
        }
        if (hit_shield(g, bx, by, bw, PBULLET_H)) {
            g->pbullets[i].active = 0;
            continue;
        }

        /* Tabrakan dengan Ring-Turret UFO */
        if (g->ufo.active &&
            aabb_overlap(bx, by, bw, PBULLET_H,
                         g->ufo.x_fp >> 4, UFO_Y, UFO_W, UFO_H)) {
            int ux = g->ufo.x_fp >> 4;
            g->ufo.active = 0;
            g->ufo.spawn_timer = 300;
            g->ufo.spawn_timer = 290;
            g->pbullets[i].active = 0;
            g->kills++;
            g->combo++;
            g->combo_timer = 120;
            add_score(g, 100, ux, UFO_Y + 2, COL_GOLD);
            spawn_boom(g, ux, UFO_Y);
            spawn_boom(g, ux, UFO_Y, PART_COL_FIRE);
            spawn_powerup(g, ux + 2, UFO_Y + 6, PWR_UP);
            continue;
        }

        /* Tabrakan dengan musuh formasi */
        /* Tabrakan dengan musuh formasi / diver */
        if (g->wave < BOSS_WAVE) {
            int dmg = g->pbullets[i].twin ? 2 : 1;
            for (int e = 0; e < ENEMY_COUNT; e++) {
                if (!g->enemies[e].alive) continue;
                int ew = enemy_widths[g->enemies[e].type];
                if (aabb_overlap(bx, by, bw, PBULLET_H,
                                 g->enemies[e].x, g->enemies[e].y, ew, ENEMY_H)) {
                    g->pbullets[i].active = 0;
                    if (g->enemies[e].hp > dmg) {
                        g->enemies[e].hp -= (uint8_t)dmg;
                        g->enemies[e].flash = 6;
                        spawn_sparks(g, bx + 1, by, 3, PART_COL_CYAN);
                    } else {
                        static const uint16_t pwr_mask[3] = { 3, 7, 15 };
                        static const uint16_t pwr_mask[3] = { 3, 7, 11 };
                        int base_pts = enemy_points[g->enemies[e].type];
                        if (g->enemies[e].diving) base_pts <<= 1; /* 2x Dive Bonus */
                        g->enemies[e].alive = 0;
                        g->enemies_alive--;
                        g->kills++;
                        g->combo++;
                        g->combo_timer = 110;
                        add_score(g, enemy_points[g->enemies[e].type],
                                  g->enemies[e].x, g->enemies[e].y,
                        add_score(g, base_pts, g->enemies[e].x, g->enemies[e].y,
                                  enemy_popup_col[g->enemies[e].type]);
                        spawn_boom(g, g->enemies[e].x, g->enemies[e].y - 1);
                        spawn_boom(g, g->enemies[e].x, g->enemies[e].y - 1,
                                   (g->enemies[e].type == 0) ? PART_COL_MAG : PART_COL_FIRE);
                        if ((rand16() & pwr_mask[g->difficulty]) == 0) {
                            spawn_powerup(g, g->enemies[e].x + 2, g->enemies[e].y + 4, -1);
                        }
                    }
                    break;
                }
            }
        }
    }

    /* 4. Perbarui peluru musuh (orb glowing + radial) */
    for (int i = 0; i < MAX_EBULLETS; i++) {
        if (!g->ebullets[i].active) continue;
        g->ebullets[i].x_fp += g->ebullets[i].vx_fp;
        g->ebullets[i].y_fp += g->ebullets[i].vy_fp;
        int bx = g->ebullets[i].x_fp >> 4;
        int by = g->ebullets[i].y_fp >> 4;

        int min_eb_y = (g->wave == BOSS_WAVE) ? (HUD_H + 7) : (HUD_H + 1);
        if (by <= min_eb_y || by + EBULLET_SIZE >= SCREEN_H - 1 ||
            bx < PLAY_LEFT || bx + EBULLET_SIZE > PLAY_RIGHT) {
            g->ebullets[i].active = 0;
            continue;
        }
        if (hit_shield(g, bx, by, EBULLET_SIZE, EBULLET_SIZE)) {
            g->ebullets[i].active = 0;
            continue;
        }
        /* Hitbox pemain dibuat ramping (10x8) di tengah pesawat agar adil */
        if (aabb_overlap(bx, by, EBULLET_SIZE, EBULLET_SIZE,
                         px + 2, py + 2, PLAYER_W - 4, PLAYER_H - 4)) {
            g->ebullets[i].active = 0;
            damage_player(g, px, py);
            if (g->state != ST_PLAY) return;
        }
    }

    /* 5. Cabang khusus Wave 4 (Mothership Boss) */
    if (g->wave == BOSS_WAVE) {
        update_boss(g, px, py);
        return;
    }

    /* Cek kondisi gelombang formasi bersih */
    if (g->enemies_alive <= 0) {
        g->state = ST_WAVECLEAR;
        g->screen_ver++;
        return;
    }

    /* 6. Perbarui Ring-Turret UFO + tembakan radial */
    if (!g->ufo.active) {
        if (g->ufo.spawn_timer > 0) {
            g->ufo.spawn_timer--;
        } else {
            g->ufo.active = 1;
            g->ufo.fire_timer = 45;
            if (rand16() & 1) {
                g->ufo.x_fp = PLAY_LEFT << 4;
                g->ufo.vx_fp = 13;
            } else {
                g->ufo.x_fp = (PLAY_RIGHT - UFO_W) << 4;
                g->ufo.vx_fp = -13;
            }
        }
    } else {
        g->ufo.x_fp += g->ufo.vx_fp;
        int ux = g->ufo.x_fp >> 4;
        if (g->ufo.fire_timer > 0) {
            g->ufo.fire_timer--;
        } else {
            spawn_radial_burst(g, ux + 4, UFO_Y + 4, 8, 0);
            g->ufo.fire_timer = 85;
        }
        if (ux < PLAY_LEFT - 2 || ux + UFO_W > PLAY_RIGHT + 2) {
            g->ufo.active = 0;
            g->ufo.spawn_timer = 280 + (int)(rand16() & 127);
            g->ufo.spawn_timer = 270 + (int)(rand16() & 127);
        }
    }

    /* 7. Tembakan balasan formasi musuh secara acak */
    /* 7. Perbarui Dive Raiders (ala Galaga) */
    update_divers(g, px, py);
    if (g->state != ST_PLAY) return;

    /* 8. Tembakan balasan formasi musuh secara acak */
    if (g->enemy_fire_timer > 0) {
        g->enemy_fire_timer--;
    } else {
        static const int fire_base[3] = { 60, 38, 22 };
        static const int fire_min[3]  = { 26, 15, 8  };
        static const int fire_base[3] = { 58, 36, 22 };
        static const int fire_min[3]  = { 24, 15, 8  };
        static const uint16_t fire_mask[3] = { 31, 15, 15 };

        spawn_enemy_bullet(g);
        int base_cd = fire_base[g->difficulty] - ((g->wave - 1) << 2);
        if (base_cd < fire_min[g->difficulty]) base_cd = fire_min[g->difficulty];
        g->enemy_fire_timer = base_cd + (int)(rand16() & fire_mask[g->difficulty]);
    }

    for (int e = 0; e < ENEMY_COUNT; e++) {
        if (g->enemies[e].flash > 0) g->enemies[e].flash--;
        if (g->enemies[e].flash > 0 && g->enemies[e].diving != 1)
            g->enemies[e].flash--;
    }

    /* 8. Gerakan formasi musuh kiri-kanan dan turun saat menyentuh tepi (Wajib G.3) */
    /* 9. Gerakan formasi musuh kiri-kanan & turun di tepi (Wajib G.3) */
    g->enemy_move_timer++;
    if (g->enemy_move_timer >= calc_enemy_interval(g)) {
        g->enemy_move_timer = 0;

        int hit_edge = 0;
        for (int e = 0; e < ENEMY_COUNT; e++) {
            if (!g->enemies[e].alive) continue;
            int ew = enemy_widths[g->enemies[e].type];
            int nx = g->enemies[e].x + (g->enemy_dir > 0 ? ENEMY_STEP_X : -ENEMY_STEP_X);
            int nx = g->enemies[e].home_x + (g->enemy_dir > 0 ? ENEMY_STEP_X : -ENEMY_STEP_X);
            if (nx < PLAY_LEFT || nx + ew > PLAY_RIGHT) {
                hit_edge = 1;
                break;
            }
        }

        if (hit_edge) {
            int drop_y = 3 + g->difficulty;
            g->enemy_dir = -g->enemy_dir;
            for (int e = 0; e < ENEMY_COUNT; e++) {
                if (!g->enemies[e].alive) continue;
                int ew = enemy_widths[g->enemies[e].type];
                g->enemies[e].y += drop_y;
                hit_shield(g, g->enemies[e].x, g->enemies[e].y, ew, ENEMY_H);
                if (g->enemies[e].y + ENEMY_H >= PLAYER_BASE_Y) {
                    g->win = 0;
                    g->state = ST_GAMEOVER;
                    g->screen_ver++;
                    return;
                g->enemies[e].home_y += drop_y;
                if (g->enemies[e].diving == 0) {
                    g->enemies[e].y = g->enemies[e].home_y;
                    hit_shield(g, g->enemies[e].x, g->enemies[e].y, ew, ENEMY_H);
                    if (g->enemies[e].y + ENEMY_H >= PLAYER_BASE_Y) {
                        g->win = 0;
                        g->state = ST_GAMEOVER;
                        g->screen_ver++;
                        return;
                    }
                }
            }
        } else {
            int dx = (g->enemy_dir > 0) ? ENEMY_STEP_X : -ENEMY_STEP_X;
            for (int e = 0; e < ENEMY_COUNT; e++) {
                if (!g->enemies[e].alive) continue;
                g->enemies[e].x += dx;
                g->enemies[e].home_x += dx;
                if (g->enemies[e].diving == 0) {
                    g->enemies[e].x = g->enemies[e].home_x;
                }
            }
        }
    }
}

/* ---- Renderer Diferensial (Tanpa fb_clear per frame) -------------------- */
typedef struct {
    int screen_ver;
    int last_diff;
    int last_ship;
    int last_blink;
    int last_intro;

    int px, py;
    int pvisible;
    int pshield;
    int thrust;
    int muzzle;

    int score;
    int wave;
    int lives;
    int bombs;
    int weapon_lv;
    int combo_mult;
    int pwr_bar;
    int boss_hp;
    uint8_t border_col;

    int bomb_r;
    int bomb_cx, bomb_cy;

    int beam_x, beam_y, beam_w;

    int ex[ENEMY_COUNT];
    int ey[ENEMY_COUNT];
    uint8_t ealive[ENEMY_COUNT];
    uint8_t eflash[ENEMY_COUNT];
    uint8_t ehp[ENEMY_COUNT];

    int ux;
    uint8_t uact;

    int bx, by;
    uint8_t bact;
    uint8_t bflash;

    int pbx[MAX_PBULLETS], pby[MAX_PBULLETS];
    uint8_t pbact[MAX_PBULLETS];
    uint8_t pbw[MAX_PBULLETS];

    int ebx[MAX_EBULLETS], eby[MAX_EBULLETS];
    uint8_t ebact[MAX_EBULLETS];

    int partx[MAX_PARTS], party[MAX_PARTS];
    uint8_t partcol[MAX_PARTS];
    uint8_t partact[MAX_PARTS];

    int boomx[MAX_BOOMS], boomy[MAX_BOOMS];
    uint8_t boomframe[MAX_BOOMS];

    int popx[MAX_POPUPS], popy[MAX_POPUPS];
    uint8_t popact[MAX_POPUPS];

    int pwrx[MAX_POWERUPS], pwry[MAX_POWERUPS];
    uint8_t pwract[MAX_POWERUPS];

    int starx[MAX_STARS], stary[MAX_STARS];
    uint8_t starcol[MAX_STARS];

    uint8_t shields[SHIELD_COUNT][SHIELD_ROWS][SHIELD_COLS];
} render_t;

static void draw_centered(int y, const char *s, uint8_t c, int scale)
{
    int x = (SCREEN_W - fb_text_width(s, scale)) >> 1;
    fb_text_big(x, y, s, c, scale);
}

static void draw_title_shadow(int y, const char *s, uint8_t fg, uint8_t sh, int scale)
{
    int x = (SCREEN_W - fb_text_width(s, scale)) >> 1;
    fb_text_big(x + 1, y + 1, s, sh, scale);
    fb_text_big(x, y, s, fg, scale);
}

static void draw_stars_diff(const game_t *g, render_t *r)
{
    for (int i = 0; i < MAX_STARS; i++) {
        int ox = r->starx[i];
        int oy = r->stary[i];
        if (ox >= 0 && fb_get(ox, oy) == r->starcol[i]) {
            fb_pixel(ox, oy, COLOR_BLACK);
        }
        int nx = g->stars[i].x;
        int ny = g->stars[i].y_fp >> 4;
        if (fb_get(nx, ny) == COLOR_BLACK) {
            fb_pixel(nx, ny, g->stars[i].color);
        }
        r->starx[i] = nx;
        r->stary[i] = ny;
        r->starcol[i] = g->stars[i].color;
    }
}

static void draw_menu_difficulty(int diff)
static void draw_menu_panels(int diff, int ship_id)
{
    static const char *const labels[3] = { "MUDAH", "NORMAL", "SULIT" };
    fb_rect(42, 66, 76, 22, COLOR_BLACK);
    fb_frame(42, 66, 76, 22, COL_HUD_LINE);
    static const char *const diff_lbl[3] = { "MUDAH", "NORMAL", "SULIT" };
    static const char *const ship_perk[3] = { "SEIMBANG", "CEPAT", "SHIELD+" };

    /* Panel Kiri: Pilih Pesawat (Hangar) */
    fb_rect(8, 61, 68, 35, COLOR_BLACK);
    fb_frame(8, 61, 68, 35, COLOR_CYAN);
    fb_text(13, 64, "<", COLOR_YELLOW);
    fb_text(67, 64, ">", COLOR_YELLOW);
    fb_text(28, 64, ship_names[ship_id], PALETTE[ship_laser_col[ship_id]]);
    draw_player_ship(35, 72, ship_id, 0);
    if (ship_id == 2) draw_shield_bubble(35, 72, PALETTE[8], 0);
    fb_text(21, 88, ship_perk[ship_id], COLOR_GRAY);

    /* Panel Kanan: Pilih Kesulitan */
    fb_rect(84, 61, 68, 35, COLOR_BLACK);
    fb_frame(84, 61, 68, 35, COL_HUD_LINE);
    fb_text(98, 64, "LEVEL", COLOR_WHITE);
    for (int i = 0; i < 3; i++) {
        int y = 69 + i * 6;
        int y = 73 + i * 7;
        uint8_t col = (i == diff) ? COLOR_YELLOW : COLOR_GRAY;
        if (i == diff) {
            fb_text(47, y, ">", COLOR_CYAN);
            fb_text(109, y, "<", COLOR_CYAN);
            fb_text(89, y, ">", COLOR_CYAN);
            fb_text(143, y, "<", COLOR_CYAN);
        }
        draw_centered(y, labels[i], col, 1);
        fb_text(104, y, diff_lbl[i], col);
    }
}

static void draw_hud_values(const game_t *g, render_t *r)
{
    if (g->score != r->score) {
        fb_rect(20, 2, 24, 6, COLOR_BLACK);
        fb_number(20, 2, g->score, COLOR_YELLOW);
        r->score = g->score;
    }

    int cm = (g->combo >= 8) ? 4 : (g->combo >= 5) ? 3 : (g->combo >= 2) ? 2 : 1;
    if (cm != r->combo_mult) {
        fb_rect(45, 2, 10, 6, COLOR_BLACK);
        if (cm == 2)      fb_text(45, 2, "X2", COLOR_CYAN);
        else if (cm == 3) fb_text(45, 2, "X3", COLOR_MAGENTA);
        else if (cm == 4) fb_text(45, 2, "X4", COL_GOLD);
        r->combo_mult = cm;
    }

    if (g->wave != r->wave) {
        fb_rect(58, 2, 18, 6, COLOR_BLACK);
        fb_rect(57, 2, 18, 6, COLOR_BLACK);
        if (g->wave == BOSS_WAVE) {
            fb_text(58, 2, "BOSS", COLOR_RED);
            fb_text(57, 2, "BOSS", COLOR_RED);
        } else {
            fb_text(58, 2, "W", COLOR_WHITE);
            fb_number(63, 2, g->wave, PALETTE[14]);
            fb_text(57, 2, "W", COLOR_WHITE);
            fb_number(62, 2, g->wave, PALETTE[14]);
        }
        r->wave = g->wave;
    }

    if (g->weapon_lv != r->weapon_lv) {
        fb_rect(78, 2, 14, 6, COLOR_BLACK);
        fb_text(78, 2, "L", COLOR_GRAY);
        fb_number(83, 2, g->weapon_lv, (g->weapon_lv == 3) ? COLOR_CYAN : PALETTE[12]);
        fb_rect(76, 2, 10, 6, COLOR_BLACK);
        fb_text(76, 2, "L", COLOR_GRAY);
        fb_number(80, 2, g->weapon_lv, (g->weapon_lv == 3) ? COLOR_CYAN : PALETTE[12]);
        r->weapon_lv = g->weapon_lv;
    }

    if (g->bombs != r->bombs) {
        fb_rect(88, 2, 12, 6, COLOR_BLACK);
        fb_text(88, 2, "B", COLOR_CYAN);
        fb_number(92, 2, g->bombs, COLOR_WHITE);
        r->bombs = g->bombs;
    }

    int bar = g->rapid_timer >> 5;
    if (bar > 14) bar = 14;
    if (bar > 12) bar = 12;
    if (bar != r->pwr_bar) {
        fb_rect(94, 2, 22, 6, COLOR_BLACK);
        fb_rect(101, 2, 18, 6, COLOR_BLACK);
        if (bar > 0) {
            fb_text(94, 2, "R", COLOR_ORANGE);
            fb_rect(99, 3, bar, 3, COLOR_ORANGE);
            fb_text(101, 2, "R", COLOR_ORANGE);
            fb_rect(106, 3, bar, 3, COLOR_ORANGE);
        }
        r->pwr_bar = bar;
    }

    /* Ikon hati merah (8x7) di pojok kanan atas */
    if (g->lives != r->lives) {
        fb_rect(120, 1, 39, 8, COLOR_BLACK);
        for (int i = 0; i < g->lives; i++) {
            draw_sprite_4bpp(150 - (i * 10), 1, 8, 7, SPR_HEART, 0, 0);
            draw_sprite_4bpp(150 - (i * 10), 1, 8, 7, SPR_HEART, 0, 0, 0);
        }
        r->lives = g->lives;
    }

    /* Boss HP Bar di bawah garis HUD */
    int cur_bhp = g->boss.active ? g->boss.hp : -1;
    if (cur_bhp != r->boss_hp) {
        fb_rect(26, HUD_H + 1, 108, 5, COLOR_BLACK);
        if (cur_bhp > 0) {
            int fill = 0;
            int target = (cur_bhp << 6) + (cur_bhp << 5) + (cur_bhp << 3); /* cur_bhp * 104 */
            int target = (cur_bhp << 6) + (cur_bhp << 5) + (cur_bhp << 3);
            int acc = 0;
            while (fill < 104 && acc < target) {
                acc += g->boss.max_hp;
                fill++;
            }
            fb_frame(27, HUD_H + 1, 106, 5, COLOR_WHITE);
            if (fill > 0) {
                uint8_t bcol = (cur_bhp <= (g->boss.max_hp >> 1)) ? COLOR_RED : COLOR_MAGENTA;
                fb_rect(28, HUD_H + 2, fill, 3, bcol);
            }
        }
        r->boss_hp = cur_bhp;
    }
}

static void draw_static_screen(const game_t *g, render_t *r)
{
    fb_clear(COLOR_BLACK);
    for (int i = 0; i < MAX_STARS; i++) r->starx[i] = -1;

    if (g->state == ST_MENU) {
        fb_frame(1, 1, SCREEN_W - 2, SCREEN_H - 2, COL_HUD_LINE);
        draw_title_shadow(5, "SPACE", COLOR_CYAN, COL_SHADOW, 2);
        draw_title_shadow(18, "SHOOTER", COLOR_YELLOW, PALETTE[5], 2);
        draw_title_shadow(3, "GALAXY", COLOR_CYAN, COL_SHADOW, 2);
        draw_title_shadow(15, "STRIKER", COLOR_YELLOW, PALETTE[5], 2);
        draw_centered(27, "KELOMPOK 5 - KELAS C", COLOR_WHITE, 1);

        /* Showcase sprite pesawat dari paket aset */
        draw_sprite_4bpp(10, 34, 14, 10, SPR_ENEMY_0, 0, 0);
        fb_text(25, 36, "30", COLOR_WHITE);
        /* Showcase musuh & UFO */
        draw_sprite_4bpp(10, 35, 14, 10, SPR_ENEMY_0, 0, 0, 0);
        fb_text(25, 37, "30", COLOR_WHITE);
        draw_sprite_4bpp(44, 35, 12, 10, SPR_ENEMY_1, 0, 0, 0);
        fb_text(57, 37, "20", COLOR_WHITE);
        draw_sprite_4bpp(77, 35, 12, 10, SPR_ENEMY_2, 0, 0, 0);
        fb_text(90, 37, "10", COLOR_WHITE);
        draw_sprite_4bpp(109, 34, 12, 12, SPR_UFO, 0, 0, 0);
        fb_text(123, 37, "100", COL_GOLD);

        draw_sprite_4bpp(44, 34, 12, 10, SPR_ENEMY_1, 0, 0);
        fb_text(57, 36, "20", COLOR_WHITE);
        draw_centered(48, "PANAH:GERAK  SPASI:TEMBAK", COLOR_GRAY, 1);
        draw_centered(54, "X/SHIFT:NOVA BOMB  P:JEDA", PALETTE[14], 1);

        draw_sprite_4bpp(77, 34, 12, 10, SPR_ENEMY_2, 0, 0);
        fb_text(90, 36, "10", COLOR_WHITE);

        draw_sprite_4bpp(109, 33, 12, 12, SPR_UFO, 0, 0);
        fb_text(123, 36, "100", COL_GOLD);

        draw_centered(49, "PANAH:GERAK   SPASI:TEMBAK", COLOR_GRAY, 1);
        draw_centered(57, "UP:SENJATA  S:SHIELD  P:JEDA", PALETTE[14], 1);

        draw_menu_difficulty(g->difficulty);
        draw_menu_panels(g->difficulty, g->ship_id);
        r->last_diff = g->difficulty;
        r->last_ship = g->ship_id;
        r->last_blink = -1;

        /* Hero ship preview dengan shield bubble di bagian bawah */
        draw_sprite_4bpp(18, 99, PLAYER_W, PLAYER_H, SPR_PLAYER, 0, 0);
        draw_shield_bubble(18, 99, PALETTE[8], 0);
        draw_sprite_4bpp(126, 98, BOSS_W, BOSS_H, SPR_BOSS, 0, 0);

        if (g->hi_score > 0) {
            fb_text(44, 92, "TERTINGGI:", COLOR_DARKGRAY);
            fb_number(88, 92, g->hi_score, COL_GOLD);
            fb_text(42, 99, "TERTINGGI:", COLOR_DARKGRAY);
            fb_number(86, 99, g->hi_score, COL_GOLD);
        }
        return;
    }

    if (g->state == ST_PAUSE) {
        fb_frame(24, 30, 112, 58, COLOR_CYAN);
        fb_frame(26, 32, 108, 54, COL_HUD_LINE);
        draw_title_shadow(42, "JEDA", COLOR_YELLOW, COL_SHADOW, 2);
        draw_centered(62, "P / ENTER : LANJUT", COLOR_WHITE, 1);
        draw_centered(72, "ESC : MENU UTAMA", COLOR_GRAY, 1);
        return;
    }

    if (g->state == ST_WAVECLEAR) {
        int next_boss = (g->wave + 1 == BOSS_WAVE);
        fb_frame(12, 24, 136, 72, next_boss ? COLOR_RED : COLOR_GREEN);
        fb_frame(14, 26, 132, 68, next_boss ? PALETTE[5] : COL_DARKGREEN);
        draw_title_shadow(34, "GELOMBANG", COLOR_GREEN, COL_DARKGREEN, 1);
        draw_title_shadow(43, "BERSIH!", COLOR_YELLOW, PALETTE[5], 2);
        fb_text(44, 60, "SKOR:", COLOR_WHITE);
        fb_number(70, 60, g->score, COLOR_YELLOW);
        draw_centered(71, next_boss ? "AWAS! MOTHERSHIP BOSS!" : "SIAP GELOMBANG BERIKUTNYA!",
        fb_frame(12, 22, 136, 76, next_boss ? COLOR_RED : COLOR_GREEN);
        fb_frame(14, 24, 132, 72, next_boss ? PALETTE[5] : COL_DARKGREEN);
        draw_title_shadow(31, "GELOMBANG", COLOR_GREEN, COL_DARKGREEN, 1);
        draw_title_shadow(40, "BERSIH!", COLOR_YELLOW, PALETTE[5], 2);
        fb_text(44, 58, "SKOR:", COLOR_WHITE);
        fb_number(70, 58, g->score, COLOR_YELLOW);
        draw_centered(70, next_boss ? "AWAS! MOTHERSHIP BOSS!" : "SIAP GELOMBANG BERIKUTNYA!",
                      next_boss ? COLOR_RED : COLOR_CYAN, 1);
        draw_centered(83, "TEKAN ENTER LANJUT", COLOR_WHITE, 1);
        draw_centered(84, "TEKAN ENTER LANJUT", COLOR_WHITE, 1);
        return;
    }

    if (g->state == ST_GAMEOVER) {
        uint8_t col = g->win ? COLOR_GREEN : COLOR_RED;
        uint8_t sh  = g->win ? COL_DARKGREEN : PALETTE[5];
        fb_frame(12, 18, 136, 84, col);
        fb_frame(14, 20, 132, 80, COLOR_DARKGRAY);
        draw_title_shadow(28, g->win ? "MENANG!" : "GAME OVER", col, sh, 2);
        const char *rank = (g->score >= 2500) ? "S" :
                           (g->score >= 1500) ? "A" :
                           (g->score >= 700)  ? "B" : "C";
        fb_frame(10, 12, 140, 96, col);
        fb_frame(12, 14, 136, 92, COLOR_DARKGRAY);
        draw_title_shadow(20, g->win ? "MENANG!" : "GAME OVER", col, sh, 2);

        fb_text(38, 50, "SKOR AKHIR:", COLOR_WHITE);
        fb_number(88, 50, g->score, COLOR_YELLOW);
        fb_text(28, 40, "SKOR AKHIR :", COLOR_WHITE);
        fb_number(82, 40, g->score, COLOR_YELLOW);

        fb_text(38, 60, "TERTINGGI :", COLOR_GRAY);
        fb_number(88, 60, g->hi_score, COLOR_CYAN);
        fb_text(28, 49, "TERTINGGI  :", COLOR_GRAY);
        fb_number(82, 49, g->hi_score, COLOR_CYAN);

        draw_centered(75, "ENTER : MAIN LAGI", COLOR_WHITE, 1);
        draw_centered(86, "ESC   : MENU UTAMA", COLOR_GRAY, 1);
        fb_text(28, 58, "MAX COMBO  :", COLOR_GRAY);
        fb_number(82, 58, g->max_combo, COLOR_MAGENTA);

        fb_text(28, 67, "PERINGKAT  :", COLOR_WHITE);
        fb_text_big(82, 65, rank, COL_GOLD, 2);

        draw_centered(83, "ENTER : MAIN LAGI", COLOR_WHITE, 1);
        draw_centered(93, "ESC   : MENU UTAMA", COLOR_GRAY, 1);
        return;
    }

    /* ST_PLAY: HUD statis + reset cache */
    fb_text(2, 2, "SKOR", COLOR_WHITE);
    fb_rect(0, HUD_H - 1, SCREEN_W, 1, COL_HUD_LINE);
    fb_rect(0, SCREEN_H - 1, SCREEN_W, 1, COL_HUD_LINE);

    r->score = -1;
    r->wave  = -1;
    r->lives = -1;
    r->bombs = -1;
    r->weapon_lv = -1;
    r->combo_mult = -1;
    r->pwr_bar = -1;
    r->boss_hp = -2;
    r->last_intro = 0;
    r->border_col = COL_HUD_LINE;
    r->px = -1;
    r->py = PLAYER_BASE_Y;
    r->pvisible = 0;
    r->pshield = 0;
    r->thrust = 0;
    r->muzzle = 0;
    r->bomb_r = 0;
    r->beam_w = 0;
    r->uact = 0;
    r->bact = 0;
    r->bflash = 0;

    for (int i = 0; i < ENEMY_COUNT; i++) {
        r->ealive[i] = 0;
        r->ex[i] = -1;
        r->ey[i] = -1;
        r->eflash[i] = 0;
        r->ehp[i] = 0;
    }
    for (int i = 0; i < MAX_PBULLETS; i++) { r->pbact[i] = 0; r->pbw[i] = 3; }
    for (int i = 0; i < MAX_EBULLETS; i++) r->ebact[i] = 0;
    for (int i = 0; i < MAX_PARTS; i++)    r->partact[i] = 0;
    for (int i = 0; i < MAX_BOOMS; i++)    r->boomframe[i] = 0;
    for (int i = 0; i < MAX_POPUPS; i++)   r->popact[i] = 0;
    for (int i = 0; i < MAX_POWERUPS; i++) r->pwract[i] = 0;
    for (int s = 0; s < SHIELD_COUNT; s++)
        for (int rr = 0; rr < SHIELD_ROWS; rr++)
            for (int c = 0; c < SHIELD_COLS; c++)
                r->shields[s][rr][c] = 0xFF;
}

static void game_draw(const game_t *g)
{
    static render_t r = { .screen_ver = -1 };
    static int last_seg_score = -1;
    static uint16_t last_led = 0xFFFF;

    /* 7-segment: 4 digit desimal skor */
    if (g->score != last_seg_score) {
        int s = g->score;
        if (s > 9999) s = 9999;
        score_show(s / 100, s % 100);
        last_seg_score = g->score;
    }

    /* LED Basys 3: nyawa, wave, weapon/shield/combo */
    /* LED Basys 3: nyawa, wave, weapon/shield/bomb/combo */
    uint16_t led = (uint16_t)(((1u << g->lives) - 1u) |
                              (((1u << g->wave) - 1u) << 4));
    if (g->weapon_lv >= 2)   led |= (1u << 8);
    if (g->weapon_lv >= 3)   led |= (1u << 9);
    if (g->shield_hp > 0)    led |= (1u << 10);
    if (g->rapid_timer > 0)  led |= (1u << 11);
    if (g->combo >= 2)       led |= (1u << 12);
    if (g->bombs > 0)        led |= (1u << 11);
    if (g->rapid_timer > 0)  led |= (1u << 12);
    if (g->combo >= 5)       led |= (1u << 13);
    if (led != last_led) {
        led_set(led);
        last_led = led;
    }

    /* Ganti layar saat state berubah */
    if (r.screen_ver != g->screen_ver) {
        r.screen_ver = g->screen_ver;
        draw_static_screen(g, &r);
    }

    if (g->state == ST_MENU) {
        draw_stars_diff(g, &r);
        if (g->difficulty != r.last_diff) {
            draw_menu_difficulty(g->difficulty);
        if (g->difficulty != r.last_diff || g->ship_id != r.last_ship) {
            draw_menu_panels(g->difficulty, g->ship_id);
            r.last_diff = g->difficulty;
            r.last_ship = g->ship_id;
        }
        int blink = (int)((frame_count() >> 4) & 1);
        if (blink != r.last_blink) {
            fb_rect(42, 102, 76, 7, COLOR_BLACK);
            if (blink) draw_centered(102, "TEKAN ENTER", COLOR_WHITE, 1);
            fb_rect(36, 108, 88, 7, COLOR_BLACK);
            if (blink) draw_centered(108, "TEKAN ENTER MULAI", COLOR_WHITE, 1);
            r.last_blink = blink;
        }
        return;
    }

    if (g->state != ST_PLAY) return;

    /* 0. Efek kilat garis batas arena */
    uint8_t bcol = (g->border_flash > 0) ? g->border_col : COL_HUD_LINE;
    /* 0. Efek kilat garis batas arena / Fever Gold */
    uint8_t bcol = (g->border_flash > 0) ? g->border_col :
                   (g->combo >= 5)       ? COL_GOLD : COL_HUD_LINE;
    if (bcol != r.border_col) {
        fb_rect(0, HUD_H - 1, SCREEN_W, 1, bcol);
        fb_rect(0, SCREEN_H - 1, SCREEN_W, 1, bcol);
        r.border_col = bcol;
    }

    /* 1. Bintang latar parallax */
    draw_stars_diff(g, &r);

    /* 2. HUD */
    draw_hud_values(g, &r);

    /* Banner intro gelombang */
    int show_intro = (g->intro_timer > 0) ? 1 : 0;
    if (show_intro != r.last_intro) {
        fb_rect(28, 60, 104, 12, COLOR_BLACK);
        fb_rect(22, 58, 116, 14, COLOR_BLACK);
        if (show_intro) {
            if (g->wave == BOSS_WAVE) {
                draw_centered(61, "WARNING: BOSS!", COLOR_RED, 1);
                draw_centered(60, "WARNING: MOTHERSHIP!", COLOR_RED, 1);
            } else {
                fb_text(64, 61, "WAVE", COLOR_CYAN);
                fb_number(84, 61, g->wave, COLOR_YELLOW);
                fb_text(64, 60, "WAVE", COLOR_CYAN);
                fb_number(84, 60, g->wave, COLOR_YELLOW);
            }
        }
        r.last_intro = show_intro;
    }

    /* 3. Perisai bunker */
    for (int s = 0; s < SHIELD_COUNT; s++) {
        int sx = shield_x_pos[s];
        for (int rr = 0; rr < SHIELD_ROWS; rr++) {
            for (int c = 0; c < SHIELD_COLS; c++) {
                uint8_t hp = g->shields[s][rr][c];
                if (hp != r.shields[s][rr][c]) {
                    uint8_t col = (hp == 2) ? PALETTE[8] :
                                  (hp == 1) ? PALETTE[6] : COLOR_BLACK;
                    fb_rect(sx + c * SHIELD_CW, SHIELD_Y + rr * SHIELD_CH,
                            SHIELD_CW, SHIELD_CH, col);
                    r.shields[s][rr][c] = hp;
                }
            }
        }
    }

    /* 4. Ring-Turret UFO (12x12) */
    /* 4. Nova Bomb Shockwave (hapus & gambar aman) */
    if (r.bomb_r > 0) {
        draw_shockwave_ring(r.bomb_cx, r.bomb_cy, r.bomb_r, 1);
    }
    if (g->bomb_r > 0) {
        draw_shockwave_ring(g->bomb_cx, g->bomb_cy, g->bomb_r, 0);
        r.bomb_cx = g->bomb_cx;
        r.bomb_cy = g->bomb_cy;
    }
    r.bomb_r = g->bomb_r;

    /* 5. Boss Mega Plasma Beam (hapus lama & gambar baru) */
    if (r.beam_w > 0) {
        int bh = (SCREEN_H - 1) - r.beam_y;
        if (bh > 0) fb_rect(r.beam_x, r.beam_y, r.beam_w, bh, COLOR_BLACK);
        for (int s = 0; s < SHIELD_COUNT; s++)
            for (int rr = 0; rr < SHIELD_ROWS; rr++)
                for (int c = 0; c < SHIELD_COLS; c++)
                    r.shields[s][rr][c] = 0xFF;
        r.beam_w = 0;
    }
    if (g->boss.active && g->boss.beam_timer > 0) {
        int by0 = (g->boss.y_fp >> 4) + BOSS_H;
        int bh  = (SCREEN_H - 1) - by0;
        if (bh > 0) {
            if (g->boss.beam_timer > 25) {
                /* Garis bidik peringatan berkedip */
                if ((frame_count() & 2) == 0) {
                    fb_rect(g->boss.beam_x - 1, by0, 2, bh, COLOR_RED);
                    r.beam_x = g->boss.beam_x - 1;
                    r.beam_y = by0;
                    r.beam_w = 2;
                }
            } else {
                /* Kolom Mega Laser 10 px */
                uint8_t outer = (frame_count() & 1) ? COLOR_MAGENTA : COLOR_CYAN;
                fb_rect(g->boss.beam_x - 5, by0, 10, bh, outer);
                fb_rect(g->boss.beam_x - 2, by0, 4, bh, COLOR_WHITE);
                r.beam_x = g->boss.beam_x - 5;
                r.beam_y = by0;
                r.beam_w = 10;
            }
        }
    }

    /* 6. Ring-Turret UFO (12x12) */
    int ux = g->ufo.x_fp >> 4;
    if (r.uact && (!g->ufo.active || ux != r.ux)) {
        fb_rect(r.ux, UFO_Y, UFO_W, UFO_H, COLOR_BLACK);
    }
    if (g->ufo.active) {
        draw_sprite_4bpp(ux, UFO_Y, UFO_W, UFO_H, SPR_UFO, 0, HUD_H);
        draw_sprite_4bpp(ux, UFO_Y, UFO_W, UFO_H, SPR_UFO, 0, HUD_H, 0);
        r.ux = ux;
    }
    r.uact = g->ufo.active;

    /* 5. Mothership Boss (26x14) */
    /* 7. Mothership Boss (26x14) */
    int bx = g->boss.x_fp >> 4;
    int by = g->boss.y_fp >> 4;
    uint8_t bfl = (g->boss.flash > 0) ? 1 : 0;
    if (r.bact && (!g->boss.active || bx != r.bx || by != r.by || bfl != r.bflash)) {
        int ey0 = (r.by < HUD_H) ? HUD_H : r.by;
        int eh  = (r.by + BOSS_H) - ey0;
        if (eh > 0) fb_rect(r.bx, ey0, BOSS_W, eh, COLOR_BLACK);
    }
    if (g->boss.active) {
        draw_sprite_4bpp(bx, by, BOSS_W, BOSS_H, SPR_BOSS,
                         bfl ? COLOR_WHITE : 0, HUD_H);
                         bfl ? COLOR_WHITE : 0, HUD_H, 0);
        r.bx = bx;
        r.by = by;
        r.bflash = bfl;
    }
    r.bact = g->boss.active;

    /* 6. Musuh formasi 4bpp */
    /* 8. Musuh formasi & Dive Raiders */
    for (int i = 0; i < ENEMY_COUNT; i++) {
        const enemy_t *e = &g->enemies[i];
        uint8_t fl = (e->flash > 0) ? 1 : 0;
        int ew = enemy_widths[e->type];
        int changed = (e->alive != r.ealive[i]) ||
                      (e->alive && (e->x != r.ex[i] || e->y != r.ey[i] ||
                                    fl != r.eflash[i] || e->hp != r.ehp[i]));
        if (changed) {
            if (r.ealive[i]) {
                int ey0 = (r.ey[i] < HUD_H) ? HUD_H : r.ey[i];
                int eh  = (r.ey[i] + ENEMY_H) - ey0;
                if (eh > 0) fb_rect(r.ex[i], ey0, ew, eh, COLOR_BLACK);
            }
            if (e->alive) {
                uint8_t tint = fl ? COLOR_WHITE : 0;
                uint8_t tint = fl ? (e->diving == 1 ? COLOR_YELLOW : COLOR_WHITE) : 0;
                draw_sprite_4bpp(e->x, e->y, ew, ENEMY_H,
                                 enemy_sprites[e->type], tint, HUD_H);
                                 enemy_sprites[e->type], tint, HUD_H, 0);
                if (e->hp > 1 && !fl && e->y >= HUD_H) {
                    fb_rect(e->x + 3, e->y, ew - 6, 1, COL_GOLD);
                }
                r.ex[i] = e->x;
                r.ey[i] = e->y;
                r.eflash[i] = fl;
                r.ehp[i] = e->hp;
            }
            r.ealive[i] = e->alive;
        }
    }

    /* 7. Lencana Power-Up Diamond (9x9) */
    static const char *const pwr_ch[4] = { "U", "R", "S", "H" };
    static const uint8_t pwr_bdr[4] = { COLOR_CYAN, COLOR_YELLOW, PALETTE[14], COLOR_RED };
    static const uint8_t pwr_fil[4] = { RGB332(0, 96, 192), PALETTE[15], RGB332(0, 32, 160), PALETTE[5] };
    /* 9. Lencana Power-Up Diamond (9x9) */
    static const char *const pwr_ch[5] = { "U", "R", "S", "H", "B" };
    static const uint8_t pwr_bdr[5] = { COLOR_CYAN, COLOR_YELLOW, PALETTE[14], COLOR_RED, COLOR_MAGENTA };
    static const uint8_t pwr_fil[5] = { RGB332(0, 96, 192), PALETTE[15], RGB332(0, 32, 160), PALETTE[5], PALETTE[10] };
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (r.pwract[i]) {
            fb_rect(r.pwrx[i], r.pwry[i], 9, 9, COLOR_BLACK);
            if (r.pwry[i] + 9 >= SHIELD_Y && r.pwry[i] <= SHIELD_Y + SHIELD_ROWS * SHIELD_CH) {
                for (int s = 0; s < SHIELD_COUNT; s++)
                    for (int rr = 0; rr < SHIELD_ROWS; rr++)
                        for (int c = 0; c < SHIELD_COLS; c++)
                            r.shields[s][rr][c] = 0xFF;
            }
        }
        if (g->powerups[i].active) {
            int pwy = g->powerups[i].y_fp >> 4;
            uint8_t k = g->powerups[i].kind & 3;
            uint8_t k = g->powerups[i].kind;
            if (k >= 5) k = 0;
            draw_powerup_diamond(g->powerups[i].x, pwy, pwr_bdr[k], pwr_fil[k], pwr_ch[k]);
            r.pwrx[i] = g->powerups[i].x;
            r.pwry[i] = pwy;
        }
        r.pwract[i] = g->powerups[i].active;
    }

    /* 8. Laser pemain bercahaya */
    /* 10. Laser pemain bercahaya */
    for (int i = 0; i < MAX_PBULLETS; i++) {
        if (r.pbact[i]) {
            fb_rect(r.pbx[i], r.pby[i], r.pbw[i], PBULLET_H, COLOR_BLACK);
        }
        if (g->pbullets[i].active) {
            int nx = g->pbullets[i].x_fp >> 4;
            int ny = g->pbullets[i].y_fp >> 4;
            draw_player_laser(nx, ny, g->pbullets[i].glow_col, g->pbullets[i].twin);
            r.pbx[i] = nx;
            r.pby[i] = ny;
            r.pbw[i] = g->pbullets[i].twin ? 7 : 3;
        }
        r.pbact[i] = g->pbullets[i].active;
    }

    /* 9. Orb plasma musuh (3x3) */
    /* 11. Orb plasma musuh (3x3) */
    for (int i = 0; i < MAX_EBULLETS; i++) {
        if (r.ebact[i]) {
            fb_rect(r.ebx[i], r.eby[i], EBULLET_SIZE, EBULLET_SIZE, COLOR_BLACK);
        }
        if (g->ebullets[i].active) {
            int nx = g->ebullets[i].x_fp >> 4;
            int ny = g->ebullets[i].y_fp >> 4;
            draw_enemy_orb(nx, ny, g->ebullets[i].rim_col, g->ebullets[i].glow_col);
            r.ebx[i] = nx;
            r.eby[i] = ny;
        }
        r.ebact[i] = g->ebullets[i].active;
    }

    /* 10. Ledakan Pixel Art Multi-Warna (12x12, 2 frame) */
    /* 12. Partikel percikan (aman tanpa menghapus sprite) */
    for (int i = 0; i < MAX_PARTS; i++) {
        if (r.partact[i]) {
            if (fb_get(r.partx[i], r.party[i]) == r.partcol[i]) {
                fb_pixel(r.partx[i], r.party[i], COLOR_BLACK);
            }
        }
        if (g->parts[i].life > 0) {
            int nx = g->parts[i].x_fp >> 4;
            int ny = g->parts[i].y_fp >> 4;
            if (nx >= 1 && nx < SCREEN_W - 1 && ny >= HUD_H + 1 && ny < SCREEN_H - 2) {
                if (fb_get(nx, ny) == COLOR_BLACK) {
                    fb_pixel(nx, ny, g->parts[i].color);
                }
                r.partx[i] = nx;
                r.party[i] = ny;
                r.partcol[i] = g->parts[i].color;
                r.partact[i] = 1;
            } else {
                r.partact[i] = 0;
            }
        } else {
            r.partact[i] = 0;
        }
    }

    /* 13. Ledakan Pixel Art Multi-Warna (12x12, 2 frame) */
    for (int i = 0; i < MAX_BOOMS; i++) {
        uint8_t nf = (g->booms[i].timer > 5) ? 1 :
                     (g->booms[i].timer > 0) ? 2 : 0;
        if (nf != r.boomframe[i]) {
            if (r.boomframe[i] != 0) {
                fb_rect(r.boomx[i], r.boomy[i], 12, 12, COLOR_BLACK);
            }
            if (nf == 1) {
                draw_sprite_4bpp(g->booms[i].x, g->booms[i].y, 12, 12, SPR_BOOM_1, 0, HUD_H);
                draw_sprite_4bpp(g->booms[i].x, g->booms[i].y, 12, 12, SPR_BOOM_1, 0, HUD_H, 0);
                r.boomx[i] = g->booms[i].x;
                r.boomy[i] = g->booms[i].y;
            } else if (nf == 2) {
                draw_sprite_4bpp(g->booms[i].x, g->booms[i].y, 12, 12, SPR_BOOM_2, 0, HUD_H);
                draw_sprite_4bpp(g->booms[i].x, g->booms[i].y, 12, 12, SPR_BOOM_2, 0, HUD_H, 0);
                r.boomx[i] = g->booms[i].x;
                r.boomy[i] = g->booms[i].y;
            }
            r.boomframe[i] = nf;
        }
    }

    /* 11. Popup skor melayang */
    /* 14. Popup skor melayang */
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (r.popact[i]) {
            fb_rect(r.popx[i], r.popy[i], 16, 5, COLOR_BLACK);
        }
        if (g->popups[i].life > 0) {
            fb_number(g->popups[i].x, g->popups[i].y, g->popups[i].val, g->popups[i].color);
            r.popx[i] = g->popups[i].x;
            r.popy[i] = g->popups[i].y;
            r.popact[i] = 1;
        } else {
            r.popact[i] = 0;
        }
    }

    /* 12. Pesawat pemain 4bpp + Energy Shield Bubble + api pendorong kembar */
    /* 15. Pesawat pemain + Shield Bubble + Muzzle Flash + Api Pendorong Dinamis */
    int px = g->player_x_fp >> 4;
    int py = g->player_y_fp >> 4;
    int pvis = (g->invuln_timer == 0) || ((g->invuln_timer & 4) != 0);
    int psh = (g->shield_hp > 0) ? 1 : 0;
    int thr = (int)((frame_count() >> 1) & 1);
    int thr = (int)((frame_count() >> 1) & 1) + (g->player_dy < 0 ? 2 : 0);
    int muz = (g->muzzle_timer > 0) ? 1 : 0;
    if (px != r.px || py != r.py || pvis != r.pvisible ||
        psh != r.pshield || thr != r.thrust) {
        psh != r.pshield || thr != r.thrust || muz != r.muzzle) {
        if ((r.pvisible || r.pshield) && r.px >= 0) {
            if (r.pshield) {
                int ey0 = r.py - 2;
                int eh  = 16;
                if (ey0 + eh >= SCREEN_H) eh = SCREEN_H - 1 - ey0;
                if (eh > 0) fb_rect(r.px - 2, ey0, PLAYER_W + 4, eh, COLOR_BLACK);
            } else {
                int eh = PLAYER_H + 1;
                if (r.py + eh >= SCREEN_H) eh = SCREEN_H - 1 - r.py;
                if (eh > 0) fb_rect(r.px, r.py, PLAYER_W, eh, COLOR_BLACK);
            }
            int ey0 = r.py - 2;
            int eh  = 17;
            if (ey0 < HUD_H) { eh -= (HUD_H - ey0); ey0 = HUD_H; }
            if (ey0 + eh >= SCREEN_H) eh = SCREEN_H - 1 - ey0;
            if (eh > 0) fb_rect(r.px - 2, ey0, PLAYER_W + 4, eh, COLOR_BLACK);
        }
        if (pvis) {
            draw_sprite_4bpp(px, py, PLAYER_W, PLAYER_H, SPR_PLAYER, 0, HUD_H);
            if (thr && py + PLAYER_H < SCREEN_H - 1) {
                fb_pixel(px + 2, py + PLAYER_H, PALETTE[7]);
                fb_pixel(px + 11, py + PLAYER_H, PALETTE[7]);
            draw_player_ship(px, py, g->ship_id, HUD_H);
            if (muz && py - 1 >= HUD_H) {
                fb_pixel(px + 6, py - 1, PALETTE[1]);
                fb_pixel(px + 7, py - 1, PALETTE[7]);
            }
            if (py + PLAYER_H < SCREEN_H - 1) {
                uint8_t fcol = (thr & 1) ? PALETTE[7] : PALETTE[6];
                fb_pixel(px + 2, py + PLAYER_H, fcol);
                fb_pixel(px + 11, py + PLAYER_H, fcol);
                if (thr >= 2 && py + PLAYER_H + 1 < SCREEN_H - 1) {
                    fb_pixel(px + 2, py + PLAYER_H + 1, PALETTE[4]);
                    fb_pixel(px + 11, py + PLAYER_H + 1, PALETTE[4]);
                }
            }
        }
        if (psh) {
            uint8_t scol = ((frame_count() >> 2) & 1) ? PALETTE[8] : PALETTE[14];
            draw_shield_bubble(px, py, scol, HUD_H);
        }
        r.px = px;
        r.py = py;
        r.pvisible = pvis;
        r.pshield = psh;
        r.thrust = thr;
        r.muzzle = muz;
    }
}

int main(void)
{
    game_t g;
    hal_init();
    game_init(&g);
    for (;;) {
        wait_vsync();
        game_input(&g);
        game_update(&g);
        game_draw(&g);
    }
}
