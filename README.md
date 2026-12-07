# Galaxy Striker DX — Game 2D pada Prosesor RISC-V di FPGA Basys 3

Proyek Akhir Mata Kuliah **Sistem Tertanam**, Program Studi Sarjana Terapan Teknik Elektronika, Fakultas Vokasi — Universitas Negeri Yogyakarta, Semester Gasal 2026/2027.  
Dosen Pengampu: **Faris Yusuf Baktiar, M.Cs.**

---

## 1. Identitas Kelompok

- **Nama Game:** Galaxy Striker DX (Penembak Luar Angkasa Mini)
- **Kelompok:** Kelompok 05
- **Kelas:** C
- **Video Demo YouTube:** https://youtu.be/bLKSW61lQr8

| No | Nama Lengkap | NIM | Tugas / Peran |
| --- | --- | --- | --- |
| 1 | `Mukhammad Rusdi Khakim` | `25090620016` | `Periferal Cycle Timer 32-bit: modul VHDL, testbench, integrasi MMIO 0x2000_0020, fungsi cycle_count() di HAL, dokumentasi` |
| 2 | `Fatchurrohman` | `25090620018` | `Inisialisasi proyek & build FPGA: menyiapkan RV32 Game Kit, build bitstream Vivado, pengambilan data timing/utilization, update program_init.vhd, README` |
| 3 | `Khoirul Azzam Mubarok` | `25090620017` | `Pengembangan utama game (sw/game/game.c): base game, aset/sprite, logika mode, perbaikan tampilan, perbaikan duplikasi file, merge PR` |
| 4 | `Rafif Abhyasakhi Pradenandana` | `25090620020` | `Pengunggahan/pengemasan paket RV32 Game Kit: kode hardware VHDL, software C, tools, evidence rilis ke repo, dan perancangan base Game` |
| 5 | `Arwi Kafka Wardhana` | `25090620024` | `Penyempurnaan tampilan/visual game, dokumentasi dan penyusunan laporan` |

---

## 2. Deskripsi & Fitur Game (`sw/game/game.c`)

**Galaxy Striker DX** adalah game *space shooter* 2D bergaya *arcade* yang berjalan sinkron **60 FPS** pada resolusi **160×120 RGB332** (skala 4× menjadi 640×480 di monitor VGA) menggunakan prosesor RISC-V **RV32I** di FPGA Basys 3 maupun versi uji cepat PC (SDL2).

<img width="350" alt="image" src="https://github.com/user-attachments/assets/05898cad-9372-4ed3-bd66-9276bbbe4cae" />
<img width="350" alt="image" src="https://github.com/user-attachments/assets/56f0536c-0e35-4885-9293-5979a025a760" />
<img width="350" alt="image" src="https://github.com/user-attachments/assets/1a44f941-88f5-479d-8e53-9584cb72940b" />
<img width="350" alt="image" src="https://github.com/user-attachments/assets/e18d7891-62aa-4487-9e31-6412efd5a2e3" />
<img width="350" alt="image" src="https://github.com/user-attachments/assets/55b92e66-9984-4572-a1cd-04107dda8d1c" />
<img width="350" alt="image" src="https://github.com/user-attachments/assets/63ef0397-e680-4e25-8c65-6f54d83266dc" />


### Fitur Wajib (Jobsheet Bagian G & G.3)
- Dikendalikan dengan keyboard (serta tombol board Basys 3 sebagai cadangan).
- Sinkronisasi 60 FPS menggunakan `wait_vsync()` dan *differential rendering* (tanpa `fb_clear()` tiap frame agar bebas kedip).
- Skor tampil secara *real-time* di HUD layar VGA dan **7-segment Basys 3** (`score_show`), dilengkapi indikator status pada LED.
- **Wave 1–3:** 3 baris × 7 kolom (21 musuh) bergerak berbaris kiri-kanan dan turun saat menyentuh tepi.
- Peluru pemain dibatasi maksimal **3 peluru aktif** di layar (`MAX_PBULLETS = 3`), menghancurkan musuh, dan menambah skor.
- Kondisi kalah (musuh mencapai baris pemain atau nyawa habis) dan menang (semua gelombang & Boss hancur), serta dapat diulang langsung tanpa menekan reset board.

### Fitur Bonus & Pengembangan Antarmuka (Jobsheet Bagian G.3 & G.4)
- **Menu Hangar (Pilih 3 Pesawat):** `VIPER` (seimbang), `NOVA` (lincah & *fire rate* cepat), dan `TITAN` (mulai dengan *Energy Shield* & bonus *firepower* ke Boss).
- **Pilihan Tingkat Kesulitan:** `MUDAH`, `NORMAL`, dan `SULIT`.
- **3 Jenis Musuh Berbeda per Baris (4-bpp multi-warna):** *Magenta Twin-Pod Cruiser* (menembak orb kembar), *Dark Stealth Fighter*, dan *Dark Interceptor*, ditambah *Komandan Berzirah* (2 HP).
- **Dive Raiders:** Serangan menukik berkala dari formasi ala *Galaga* dengan bonus skor 2×.
- **Ring-Turret UFO:** Musuh bonus melintas di jalur atas dengan tembakan radial 8 arah.
- **Wave 4 — Final Boss Mothership (2 Fase):** Dilengkapi *Boss HP Bar*, orb kembar, tembakan radial 5/8 arah, dan **Mega Plasma Beam** (garis bidik peringatan + kolom laser raksasa saat HP < 50%).
- **Sistem Senjata, Shield Bubble & Nova Bomb:**
  - *Upgrade* senjata `Lv 1` (Single) → `Lv 2` (Twin Laser) → `Lv 3` (Triple Spread).
  - *Diamond Power-Up:* `U` (Upgrade Senjata), `R` (Rapid Fire), `S` (Energy Shield Bubble + perbaikan bunker), `B` (+1 Nova Bomb), `H` (+1 Nyawa).
  - **Nova Bomb (`X` / `B` / `Shift`):** Gelombang kejut penghapus peluru (*bullet cancel*) + *damage* area.
- **Perisai Bunker:** 3 perisai yang dapat retak bertahap hingga hancur dan diperbaiki oleh *power-up*.
- **Layar Jeda (`P`)** serta **Layar Menang / Game Over** lengkap dengan Skor Akhir, Skor Tertinggi, Max Combo, dan Peringkat Arcade (`S`/`A`/`B`/`C`).

---

## 3. Kontrol Keyboard & Board Basys 3

| Input | Fungsi di Menu | Fungsi Saat Bermain |
| --- | --- | --- |
| `←` / `→` atau `A` / `D` | Pilih pesawat (`VIPER` / `NOVA` / `TITAN`) | Gerak pesawat kiri / kanan |
| `↑` / `↓` atau `W` / `S` | Pilih level (`MUDAH` / `NORMAL` / `SULIT`) | Gerak maju / mundur di zona bawah |
| `Spasi` | Mulai permainan | Menembak laser plasma |
| `X` / `B` / `Shift` | — | Aktifkan **Nova Bomb** |
| `P` | — | Jeda (*Pause*) / Lanjut |
| `Enter` | Mulai / Lanjut | Lanjut gelombang / Main lagi |
| `ESC` | — | Kembali ke Menu Utama (dari Jeda / Game Over) |
| `F12` *(khusus PC)* | Simpan tangkapan layar `screenshot.ppm` | Simpan tangkapan layar `screenshot.ppm` |
| `SW15` *(Basys 3)* | Atas = Reset, Bawah = Jalan | Atas = Reset, Bawah = Jalan |
| `btnU/D/L/R` & `btnC` *(Basys 3)* | Pengganti panah & Enter | Pengganti panah & Spasi |

---

## 4. Tugas Hardware RISC-V (Langkah 7)

- **Tugas yang Dikerjakan:** **Periferal Timer 32-bit** (penghitung siklus clock 25 MHz yang dapat dibaca CPU via MMIO di alamat `0x2000_0020`, serta di-reset ke `0` dengan menulis ke alamat tersebut).
- **File yang Ditambahkan / Dimodifikasi:**
  - `hw/periph/cycle_timer.vhd` — modul counter siklus 32-bit sinkron.
  - `hw/top/soc.vhd` — integrasi MMIO `0x2000_0020` (`CYCLE`).
  - `hw/sim/tb_cycle_timer.vhd` — testbench mandiri periferal timer.
  - `sw/common/hal.h`, `sw/hal_rv.c`, `sw/hal_pc.c`, `sw/game/game.c` — fungsi `cycle_count()` untuk mengukur jumlah siklus `game_update()` dan `game_draw()`.
- **Cara Membaca Pengukuran di Basys 3:**
  - `SW0 = bawah` (normal): 7-segment menampilkan **skor desimal** game.
  - `SW0 = atas, SW1 = bawah`: 7-segment menampilkan **jumlah siklus `game_update()`** (4 digit heksa, 1 siklus = 40 ns @ 25 MHz).
  - `SW0 = atas, SW1 = atas`: 7-segment menampilkan **jumlah siklus `game_draw()`** (4 digit heksa).

---

## 5. Cara Build & Menjalankan

Semua perintah dijalankan dari folder repositori (Windows: terminal **MSYS2 UCRT64**).

### a. Uji Cepat di Laptop (x86 + SDL2)
```bash
make pc APP=game        # jalankan Galaxy Striker DX di laptop
make pc APP=demo        # demo bawaan kit
make pc APP=selftest    # uji 15 kelompok instruksi RV32I
```

### b. Build & Implementasi di FPGA Basys 3 (RISC-V)
1. Compile program game untuk target RISC-V:
   ```bash
   make rv APP=game
   ```
   Perintah ini menghasilkan `build/game.elf`, `build/game.lst` (disassembly), dan memperbarui `hw/mem/program_init.vhd` (isi awal Block RAM 32 KB).
2. Buat proyek Vivado (cukup sekali) lalu bangkitkan bitstream di **Vivado 2026.1 → Tcl Console**:
   ```tcl
   cd E:/ProjectAkhir-SistemTertanam
   source hw/vivado/create_project.tcl
   source hw/vivado/build_bitstream.tcl
   ```
3. Program Basys 3 melalui *Open Hardware Manager → Auto Connect → Program Device* menggunakan `release/rv32_game.bit`, lalu pastikan **SW15 di posisi bawah**.

### c. Simulasi SoC (Opsional, GHDL)
```bash
make sim APP=selftest FRAMES=2
```

---

## 6. Struktur Folder

```text
ProjectAkhir-SistemTertanam/
├── hw/                         Hardware SoC RISC-V (VHDL)
│   ├── core/                   rv_pkg, alu, regfile, rv32i_core
│   ├── mem/                    main_mem (32 KB), fb_mem, program_init (otomatis)
│   ├── periph/                 vga_fb, ps2_rx, key_state, seg7_hex
│   ├── top/                    soc (bus MMIO), top_basys3, basys3.xdc
│   ├── sim/                    tb_soc (testbench + penangkap frame VGA)
│   └── vivado/                 create_project.tcl, build_bitstream.tcl
├── sw/                         Software C (bare-metal RV32I & PC SDL2)
│   ├── common/                 hal.h, keys.h, gfx.c, font.h, libmini.c, crt0.S, link.ld
│   ├── hal_rv.c                HAL FPGA (Memory-Mapped I/O)
│   ├── hal_pc.c                HAL Laptop (SDL2)
│   ├── demo/                   Program demo bawaan
│   ├── selftest/               Uji instruksi prosesor
│   └── game/                   game.c — Galaxy Striker DX (Kelompok 05 Kelas C)
├── tools/                      bin2vhd.py, ppm2png.py, gen_font.py
├── release/                    rv32_game.bit, utilization.txt, timing_summary.txt
└── Makefile
```

---

## 7. Sumber Aset, Kit, dan Alat Bantu AI (Atribusi)

Sesuai ketentuan Jobsheet Proyek Akhir Bagian J, berikut sumber referensi, aset, dan alat bantu yang digunakan dalam proyek ini:

1. **Kit Awal SoC & HAL:** *RV32 Game Kit* — Mata Kuliah Sistem Tertanam, Prodi Sarjana Terapan Teknik Elektronika FV UNY (Faris Yusuf Baktiar, M.Cs.).
2. **Aset Visual Sprite:** Paket aset **`spaceshooter_ByJanaChumi`** (oleh **JanaChumi**) digunakan sebagai referensi desain pesawat pemain, musuh cruiser, *ring-turret*, *mothership boss*, dan lencana *power-up*, yang kemudian dikonversi secara *offline* (downscale & kuantisasi warna) menjadi array statis **4-bit per piksel (palet 16 warna RGB332)** di `sw/game/game.c` agar sesuai dengan resolusi 160×120 dan batas memori 32 KB RV32I.
3. **Alat Bantu AI:** Pengembangan kode `sw/game/game.c`, konversi sprite 4-bpp, optimasi ukuran biner RV32I, dan penyusunan dokumentasi dibantu menggunakan **Google Antigravity (AI Coding Assistant)**, kemudian diuji dan diverifikasi oleh tim Kelompok 05 Kelas C.

---

## 8. Referensi

- S. L. Harris & D. M. Harris, *Digital Design and Computer Architecture: RISC-V Edition*, Morgan Kaufmann, 2021 (Bab 6, 7, 9).
- F. Bruno, *FPGA Programming for Beginners*, Packt Publishing, 2021 (Bab 9 VGA, Bab 10 keyboard PS/2).
- Digilent, *Basys 3 Reference Manual*.
