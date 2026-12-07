-- =============================================================================
-- tb_cycle_timer.vhd -- Testbench mandiri untuk periferal cycle_timer (32-bit)
--
-- Pengujian:
--   1. Reset sinkron (rst = '1') mengembalikan count ke 0.
--   2. Penghitungan tepat +1 per siklus clock (uji 10 siklus dan 100 siklus).
--   3. Reset perangkat lunak (clr = '1') mengembalikan count ke 0 dan lanjut naik.
--
-- Cara menjalankan di Vivado:
--   Add/set tb_cycle_timer sebagai simulation top -> Run Behavioral Simulation.
-- Cara menjalankan di GHDL:
--   ghdl -a --std=93c hw/periph/cycle_timer.vhd hw/sim/tb_cycle_timer.vhd
--   ghdl -e --std=93c tb_cycle_timer
--   ghdl -r --std=93c tb_cycle_timer
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity tb_cycle_timer is
end entity tb_cycle_timer;

architecture sim of tb_cycle_timer is
  constant TCLK : time := 40 ns; -- 25 MHz

  signal clk   : std_logic := '0';
  signal rst   : std_logic := '1';
  signal clr   : std_logic := '0';
  signal count : std_logic_vector(31 downto 0);
  signal done  : boolean := false;
begin
  clk <= not clk after TCLK / 2 when not done;

  dut : entity work.cycle_timer
    port map (
      clk   => clk,
      rst   => rst,
      clr   => clr,
      count => count
    );

  stim : process
  begin
    -- 1. Uji reset awal
    rst <= '1';
    clr <= '0';
    for i in 1 to 3 loop
      wait until rising_edge(clk);
    end loop;
    wait for 1 ns;
    assert unsigned(count) = 0
      report "FAIL: count seharusnya 0 saat reset, terbaca " &
             integer'image(to_integer(unsigned(count)))
      severity failure;

    -- Lepas reset
    rst <= '0';

    -- 2. Uji penghitungan setelah 10 siklus clock
    for i in 1 to 10 loop
      wait until rising_edge(clk);
    end loop;
    wait for 1 ns;
    assert unsigned(count) = 10
      report "FAIL: count seharusnya 10 setelah 10 siklus, terbaca " &
             integer'image(to_integer(unsigned(count)))
      severity failure;

    -- 3. Lanjutkan 90 siklus lagi (total 100 siklus)
    for i in 1 to 90 loop
      wait until rising_edge(clk);
    end loop;
    wait for 1 ns;
    assert unsigned(count) = 100
      report "FAIL: count seharusnya 100 setelah 100 siklus, terbaca " &
             integer'image(to_integer(unsigned(count)))
      severity failure;

    -- 4. Uji clear sinkron (simulasi tulis MMIO ke 0x2000_0020)
    clr <= '1';
    wait until rising_edge(clk);
    wait for 1 ns;
    assert unsigned(count) = 0
      report "FAIL: count seharusnya 0 setelah clr, terbaca " &
             integer'image(to_integer(unsigned(count)))
      severity failure;

    -- Pastikan lanjut menghitung kembali setelah clr = '0'
    clr <= '0';
    for i in 1 to 5 loop
      wait until rising_edge(clk);
    end loop;
    wait for 1 ns;
    assert unsigned(count) = 5
      report "FAIL: count seharusnya 5 setelah clr dilepas, terbaca " &
             integer'image(to_integer(unsigned(count)))
      severity failure;

    report "PASS: Semua pengujian periferal cycle_timer (32-bit) lulus!" severity note;
    done <= true;
    wait;
  end process;
end architecture sim;
