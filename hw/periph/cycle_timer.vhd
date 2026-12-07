-- =============================================================================
-- cycle_timer.vhd -- Periferal Timer 32-bit (Penghitung Siklus Clock 25 MHz)
--
-- Tugas Hardware RISC-V (Langkah 7 — Periferal Timer):
--   Menghitung jumlah siklus clock 32-bit secara sinkron (40 ns per siklus
--   pada clock 25 MHz). Dibaca CPU melalui MMIO di alamat 0x2000_0020 untuk
--   mengukur waktu eksekusi fungsi game (mis. game_update dan game_draw).
--   Menulis ke alamat 0x2000_0020 (clr = '1') mereset penghitung ke 0.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity cycle_timer is
  port (
    clk   : in  std_logic;
    rst   : in  std_logic;
    clr   : in  std_logic;
    count : out std_logic_vector(31 downto 0)
  );
end entity cycle_timer;

architecture rtl of cycle_timer is
  signal cnt : unsigned(31 downto 0) := (others => '0');
begin
  process (clk)
  begin
    if rising_edge(clk) then
      if rst = '1' or clr = '1' then
        cnt <= (others => '0');
      else
        cnt <= cnt + 1;
      end if;
    end if;
  end process;

  count <= std_logic_vector(cnt);
end architecture rtl;
