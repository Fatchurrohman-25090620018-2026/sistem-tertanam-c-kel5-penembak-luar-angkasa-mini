# SPACE SHOOTER — Penembak Luar Angkasa Mini (RV32 Game Kit)

Proyek Akhir Mata Kuliah **Sistem Tertanam**  
Sarjana Terapan Teknik Elektronika, Fakultas Vokasi, Universitas Negeri Yogyakarta (Semester Gasal 2026/2027)  
Dosen Pengampu: **Faris Yusuf Baktiar, M.Cs.**

Implementasi game 2D **SPACE SHOOTER (Penembak Luar Angkasa Mini)** pada SoC prosesor lunak **RISC-V (RV32I)** di papan FPGA **Digilent Basys 3** dengan keluaran layar **VGA 160×120 (RGB332, 60 FPS)**, input **keyboard PS/2** maupun tombol *on-board*, serta indikator **LED** dan **7-segment**.

---

## 1. Identitas Kelompok

* **Kelas:** C2
* **Kelompok:** Kelompok 05
* **Nama Game:** SPACE SHOOTER (Penembak Luar Angkasa Mini)

| No | Nama Lengkap | NIM |
| :-: | :--- | :--- |
| 1 | Mukhammad Rusdi khakim | 25090620016 |
| 2 | Khoirul Azzam Mubarok | 25090620017 |
| 3 | Fatchurrohman | 25090620018 |
| 4 | Rafif Abyashaki Pradenandana | 25090620020 |
| 5 | Arwi Kafka Wardhana | 25090620024 |


---

## 2. Link Video Demo (YouTube)

* **Tautan Video Demo di Basys 3 & Monitor VGA:** 
* **Judul Video:** 

---

## 3. Fitur Game yang Selesai

Berdasarkan implementasi pada `sw/game/game.c`, fitur yang telah selesai dan diuji meliputi:

1. **Fitur Wajib:**
   * Pesawat pemain dapat bergerak ke kiri dan ke kanan serta menembakkan peluru (maksimal 3 peluru aktif bersamaan).
   * Formasi musuh minimal 3 baris yang bergerak menyamping (kiri–kanan) dan turun setiap kali menyentuh tepi layar.
   * Tampilan skor secara *real-time* pada layar **VGA** dan **7-segment** 4-digit (`0000`–`9999`).
   * Kondisi **Kalah (*Game Over*)** apabila formasi musuh mencapai baris pemain atau nyawa pemain habis.
   * Kondisi **Menang (*Victory*)** apabila seluruh musuh/gelombang berhasil dihancurkan.
   * Fitur **main ulang (*restart*)** langsung dari menu/layar akhir tanpa perlu menekan *reset* perangkat keras.

2. **Fitur Bonus & Tambahan:**
   * Musuh dapat membalas tembakan ke arah pemain.
   * Perisai (*bunker*) pelindung yang dapat rusak secara bertahap saat terkena tembakan.
   * Kecepatan gelombang musuh meningkat seiring bertambahnya tahap/gelombang.
   * Bentuk *sprite* dan karakter musuh berbeda pada tiap baris.
   * Dua mode permainan: **Mode MISI** (5 level: Mudah, Sedang, Sulit, lengkap dengan *Boss*) dan **Mode ENDLESS**.
   * Rintangan **meteor jatuh** (pada Mode MISI, meteor yang lolos ke bawah mengurangi nyawa pemain).
   * Sistem *power-up* / item **`R`**, **`W`**, **`P`** (maksimal 8 kali), **Shield**, **Ultimate Laser**, serta fitur **Jeda (*Pause*)**.

---

## 4. Kontrol Keyboard dan Papan Basys 3

### a. Kontrol Keyboard (PC SDL2 & Keyboard USB/PS2 di Basys 3)

| Tombol | Fungsi di Menu | Fungsi saat Bermain (*Gameplay*) |
| :--- | :--- | :--- |
| **`A`** / **`Panah Kiri`** | Kembali / Batal | Gerakkan pesawat ke kiri |
| **`D`** / **`Panah Kanan`** | — | Gerakkan pesawat ke kanan |
| **`W`** / **`Panah Atas`** | Pilih opsi ke atas | — |
| **`S`** / **`Panah Bawah`** | Pilih opsi ke bawah | — |
| **`Spasi`** | Konfirmasi pilihan | Tembak peluru biasa (maks. 3 peluru) |
| **`Enter`** / **`E`** | Konfirmasi pilihan (`Enter`) | Aktifkan **Ultimate Laser** (saat energi penuh) |
| **`P`** | — | Jeda / lanjutkan permainan (*Pause*) |
| **`F12`** *(khusus PC)* | Simpan tangkapan layar (`screenshot.ppm`) | Simpan tangkapan layar (`screenshot.ppm`) |

### b. Kontrol & Indikator di Papan FPGA Basys 3

| Komponen Basys 3 | Fungsi |
| :--- | :--- |
| **SW15** | Posisi atas = menahan prosesor dalam kondisi *reset*; posisi bawah = prosesor berjalan normal |
| **btnL / btnR** | Gerak pesawat ke kiri / kanan (ekuivalen tombol panah kiri/kanan) |
| **btnU / btnD** | Navigasi menu ke atas / bawah (ekuivalen tombol panah atas/bawah) |
| **btnC** | Konfirmasi menu / menembak (ekuivalen tombol `Enter` dan `Spasi`) |
| **7-Segment (4 digit)** | Menampilkan skor permainan (`0000`–`9999`) |
| **LED0 – LED3** | Indikator sisa nyawa pemain |
| **LED4 – LED13** | Indikator bar energi untuk *Ultimate Laser* |
| **LED15** | Indikator *halt* (menyala jika prosesor menemui instruksi tak dikenal / `ecall`) |
| **Port USB HID (J2)** | Input keyboard USB (mode PS/2) |
| **Port VGA** | Keluaran tampilan ke monitor VGA (`640×480 @ 60 Hz` dari framebuffer `160×120`) |

---

## 5. Tugas Hardware RISC-V yang Dikerjakan

* **Pilihan Tugas Hardware:** `<Pilih sesuai yang dikerjakan kelompok, misal: Ekstensi M (MUL/DIV/REM) / Periferal Suara PWM / Instruksi Kustom / Framebuffer>`
* **Berkas VHDL & Software yang Dimodifikasi:**
  * `<Contoh: hw/core/rv_pkg.vhd, hw/core/alu.vhd, hw/core/rv32i_core.vhd>`
  * `<Contoh testbench: hw/sim/tb_...vhd>`
* **Ringkasan Cara Kerja & Pengujian:**
  * `<Jelaskan singkat perubahan arsitektur/modul yang ditambahkan dan hasil pengujian melalui testbench / selftest di simulasi maupun Basys 3>`

---

## 6. Cara Build dan Menjalankan Proyek

Semua perintah di bawah dijalankan dari direktori utama repositori (`rv32-game-kit/`). Pada Windows, gunakan terminal **MSYS2 UCRT64**.

### a. Build & Jalankan di Laptop (Simulasi PC dengan SDL2)

```bash
# Menjalankan game kelompok
make pc APP=game

# (Opsional) Menjalankan demo atau pengujian instruksi selftest
make pc
make pc APP=selftest
```

*(Catatan Windows MSYS2 UCRT64: apabila linker memerlukan `SDL2main` secara eksplisit, gunakan perintah berikut)*:
```bash
gcc -O2 -Wall -Wextra -Isw/common -IC:/msys64/ucrt64/include/SDL2 -Dmain=SDL_main -o build/game_pc sw/game/game.c sw/common/gfx.c sw/hal_pc.c -lmingw32 -lSDL2main -lSDL2
./build/game_pc
```

### b. Build untuk RISC-V & Pemrograman FPGA Basys 3

1. **Kompilasi kode C game ke instruksi RISC-V dan inisialisasi memori (`hw/mem/program_init.vhd`):**
   ```bash
   make rv APP=game
   ```
   *(Jika memakai ekstensi M, tambahkan `MARCH=rv32im` sesuai konfigurasi tugas hardware).*

2. **Buat proyek Vivado (cukup sekali di awal) melalui *Tcl Console* Vivado:**
   ```tcl
   cd D:/proyek/rv32-game-kit
   source hw/vivado/create_project.tcl
   ```

3. **Generate Bitstream:**
   Klik **Generate Bitstream** pada *Flow Navigator* Vivado (atau jalankan `source hw/vivado/build_bitstream.tcl`) hingga menghasilkan `release/rv32_game.bit`, `release/utilization.txt`, dan `release/timing_summary.txt`.

4. **Program ke Papan Basys 3:**
   * Sambungkan kabel micro-USB ke laptop, monitor ke port VGA, dan keyboard ke port USB J2.
   * Buka **Hardware Manager → Auto Connect → Program Device**, pilih `release/rv32_game.bit`, lalu klik **Program**.
   * Pastikan sakelar **SW15** berada di posisi **bawah** agar prosesor mulai mengeksekusi game.

### c. Simulasi Hardware (Vivado / GHDL)

* **Vivado:** Buka proyek di Vivado, pilih **Simulation → Run Simulation → Run Behavioral Simulation** (top module `tb_soc`).
* **GHDL (opsional):**
  ```bash
  make sim APP=game FRAMES=3
  ```

---

## 7. Struktur Repositori

```text
rv32-game-kit/
├── hw/                         # Desain perangkat keras (VHDL)
│   ├── core/                   # Inti prosesor RISC-V (rv_pkg, alu, regfile, rv32i_core)
│   ├── mem/                    # Memori utama 32 KB, framebuffer, dan program_init.vhd
│   ├── periph/                 # Periferal VGA, penerima PS/2, key_state, 7-segment
│   ├── top/                    # Bus MMIO SoC, top_basys3, dan constraint basys3.xdc
│   ├── sim/                    # Testbench simulasi (tb_soc dan testbench tugas hardware)
│   └── vivado/                 # Skrip Tcl pembuatan proyek & build bitstream
├── sw/                         # Perangkat lunak (C & Assembly)
│   ├── common/                 # HAL header, definisi tombol, pustaka grafis, font, crt0.S, link.ld
│   ├── hal_rv.c                # Implementasi HAL untuk target FPGA Basys 3 (MMIO)
│   ├── hal_pc.c                # Implementasi HAL untuk target PC (SDL2)
│   ├── demo/                   # Aplikasi demo bawaan kit
│   ├── selftest/               # Aplikasi uji mandiri instruksi RV32
│   └── game/                   # Kode sumber utama game kelompok (game.c)
├── tools/                      # Utilitas konversi biner ke VHDL & PPM ke PNG
├── release/                    # Bitstream akhir (rv32_game.bit) & laporan Vivado
└── Makefile                    # Otomasi kompilasi PC, RISC-V, dan simulasi
```

---

## 8. Referensi

* S. Harris & D. Harris, *Digital Design and Computer Architecture: RISC-V Edition*, Morgan Kaufmann, 2021.
* F. Bruno, *FPGA Programming for Beginners*, Packt Publishing, 2021.
* Digilent, *Basys 3 FPGA Board Reference Manual*.