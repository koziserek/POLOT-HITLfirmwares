# POLOT hardware-in-the-loop firmware

Betaflight, changed so that the [POLOT](https://github.com/koziserek/POLOT)
FPV simulator can fly it on a real flight controller over USB ("hardware in
the loop"). The board runs Betaflight on its own processor; the sim sends it
the simulated craft's gyro, accelerometer, motor speeds, battery, barometer
and GPS in place of the board's own, and takes its motor outputs back.

It builds two ways:

- **For the simulator only** (`betaflight_hitl_<BOARD>.hex`, the files
  published here). It sets up no timer, DMA or pin for the motors and sends
  them nothing, so a board with it cannot fly a real craft. It is for a
  loose board on the desk. To fly that board again, flash ordinary
  Betaflight back onto it.
- **For flying and for the simulator** (`betaflight_hitl_flyable_<BOARD>.hex`,
  built with `./build.sh --flyable`). Powered up, it is ordinary Betaflight
  with the board's own sensors and motors, and flies the craft it is in.
  When the sim asks over USB, it restarts into hardware in the loop, where
  the motors are not set up at all; after its power has been cut it flies
  again. It has run on two boards (BETAFPVG473 and HDZERO_AIO15) without
  propellers, and **has not been flown yet**, so its files are not
  published here until it has. [What it does and does not do](https://github.com/koziserek/POLOT#a-build-that-also-flies-experimental).

Betaflight's authors have no part in this version. Please bring its faults
to [POLOT's issues](https://github.com/koziserek/POLOT/issues), not to them.

## What is here

- Branch [`hitl-2026.12.2`](https://github.com/koziserek/POLOT-HITLfirmwares/tree/hitl-2026.12.2):
  Betaflight's source at its release 2026.12.2 with our change as one commit
  on top. [The change as a diff](https://github.com/koziserek/POLOT-HITLfirmwares/compare/2026.12.2...hitl-2026.12.2).
- Release [`2026.12.2-hitl2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/tag/2026.12.2-hitl2):
  the built firmware, one `betaflight_hitl_<BOARD>.hex` per board. `hitl2`
  is the version of the protocol between the sim and the board.
- `build.sh`: builds the firmware for a board from that branch.

## Boards

`<BOARD>` is the board's name as Betaflight gives it: in Betaflight
Configurator's CLI tab, `version` prints `board_name ...`.

Three boards have been tried on hardware: `FLYWOOF405S_AIO`, `BETAFPVG473`
and `HDZERO_AIO15`. The other 47 are built the same way but **have not been
tried**.

| Maker | Boards (`board_name`) |
| --- | --- |
| Aocoda | [`AOCODAF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODAF405.hex), [`AOCODAF405V2MPU6000`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODAF405V2MPU6000.hex), [`AOCODAF405V2MPU6500`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODAF405V2MPU6500.hex), [`AOCODARCF405V3`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODARCF405V3.hex), [`AOCODARCF405V3SD`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODARCF405V3SD.hex), [`AOCODARCF405_AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AOCODARCF405_AIO.hex) |
| Axisflying | [`AXISFLYINGECOF4`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_AXISFLYINGECOF4.hex) |
| BetaFPV | [`BETAFPVF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_BETAFPVF405.hex), [`BETAFPVF405_ELRS`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_BETAFPVF405_ELRS.hex), [`BETAFPVG473`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_BETAFPVG473.hex) (tried) |
| Flywoo | [`FLYWOOF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FLYWOOF405.hex), [`FLYWOOF405NANO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FLYWOOF405NANO.hex), [`FLYWOOF405PRO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FLYWOOF405PRO.hex), [`FLYWOOF405S_AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FLYWOOF405S_AIO.hex) (tried) |
| Foxeer | [`FOXEERF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FOXEERF405.hex), [`FOXEERF405V2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_FOXEERF405V2.hex) |
| GEPRC | [`GEPRCF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_GEPRCF405.hex), [`GEPRCF405_BT_HD`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_GEPRCF405_BT_HD.hex), [`GEPRC_TAKER_F405AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_GEPRC_TAKER_F405AIO.hex) |
| HAKRC | [`HAKRCF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HAKRCF405.hex), [`HAKRCF405D`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HAKRCF405D.hex), [`HAKRCF405V2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HAKRCF405V2.hex) |
| HDZero | [`HDZERO_AIO15`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HDZERO_AIO15.hex) (tried) |
| HGLRC | [`HGLRCF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HGLRCF405.hex), [`HGLRCF405AS`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HGLRCF405AS.hex), [`HGLRCF405V2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HGLRCF405V2.hex), [`HGLRC_F405_S`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_HGLRC_F405_S.hex) |
| iFlight | [`IFLIGHT_BLITZ_F405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_IFLIGHT_BLITZ_F405.hex), [`IFLIGHT_F405_AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_IFLIGHT_F405_AIO.hex), [`IFLIGHT_SUCCEX_E_F4`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_IFLIGHT_SUCCEX_E_F4.hex) |
| JHEMCU | [`JHEF405PRO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_JHEF405PRO.hex) |
| Matek | [`MATEKF405AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405AIO.hex), [`MATEKF405CTR`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405CTR.hex), [`MATEKF405MINI`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405MINI.hex), [`MATEKF405SE`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405SE.hex), [`MATEKF405STD`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405STD.hex), [`MATEKF405STD_CLONE`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405STD_CLONE.hex), [`MATEKF405TE`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405TE.hex), [`MATEKF405TE_SD`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_MATEKF405TE_SD.hex) |
| SkyStars | [`SKYSTARSF405`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SKYSTARSF405.hex), [`SKYSTARSF405AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SKYSTARSF405AIO.hex), [`SKYSTARSF405V2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SKYSTARSF405V2.hex) |
| SpeedyBee | [`SPEEDYBEEF4`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF4.hex), [`SPEEDYBEEF405AIO`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405AIO.hex), [`SPEEDYBEEF405AIOV2`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405AIOV2.hex), [`SPEEDYBEEF405MINI`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405MINI.hex), [`SPEEDYBEEF405V3`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405V3.hex), [`SPEEDYBEEF405V4`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405V4.hex), [`SPEEDYBEEF405V5`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_SPEEDYBEEF405V5.hex) |
| T-Motor | [`TMOTORF4`](https://github.com/koziserek/POLOT-HITLfirmwares/releases/download/2026.12.2-hitl2/betaflight_hitl_TMOTORF4.hex) |

## Flashing

Back the board up first, and take the propellers off.

1. In Betaflight Configurator, CLI tab: `diff all`, and save what it prints.
   Flashing erases the settings.
2. Firmware Flasher tab: Load Firmware [Local], choose the `.hex` for your
   board, tick Full chip erase, Flash Firmware.
3. CLI tab: paste your settings back and `save`.
4. Close Configurator, and choose "Betaflight on your flight controller" in
   POLOT.

Flash only the file named for your board. The rest is in
[POLOT's README](https://github.com/koziserek/POLOT#betaflight-on-your-own-flight-controller-hardware-in-the-loop):
what to set up on the board, a byte-for-byte backup and restore on Linux
(`scripts/fc-image.sh`), and how to try a board without the sim.

To go back to ordinary Betaflight, flash it with Configurator as for any
update, or restore your backup.

## Building

For a board not in the list. On Linux or WSL, with git, make, python3 and
curl:

```sh
git clone https://github.com/koziserek/POLOT-HITLfirmwares
cd POLOT-HITLfirmwares
./build.sh FLYWOOF405S_AIO      # your board's board_name; several may be named
```

It fetches the `hitl-2026.12.2` branch into `betaflight/`, then Betaflight's
own toolchain and board configs, and writes
`build/betaflight_hitl_<BOARD>.hex`. A board whose flash is too small for it
is reported and passed over.

`./build.sh --flyable <BOARD>` builds the firmware that also flies, as
`build/betaflight_hitl_flyable_<BOARD>.hex`. It has not been flown yet: try
it without propellers first.

## Licence

Betaflight is free software under the GNU General Public License, version 3
or (at your option) any later version, and so are this change to it and the
firmware files built from it (`LICENSE`). There is no warranty. The
copyright of Betaflight is its authors'.
