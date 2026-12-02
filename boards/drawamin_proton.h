// Board definition for the Draw-a-min project on the RP2350-based Proton board.
// It reuses the Pico 2 definition but declares the 80-pin RP2350B package, so
// the SDK accepts GPIO numbers above 29 (the TFT uses GPIO32-39).
//
// Untested starting point: check the flash size and any board-specific pins
// against the Proton documentation, or replace this file with an official
// Proton board header if one exists.

// pico_cmake_set PICO_PLATFORM=rp2350

#ifndef _BOARDS_DRAWAMIN_PROTON_H
#define _BOARDS_DRAWAMIN_PROTON_H

// Draw-a-min Proton board: RP2350B package
#define PICO_RP2350A 0

// Identify this as a custom board
#define DRAWAMIN_PROTON

// Use the standard RP2350 W25Q080 boot stage 2
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1

#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif

#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

#endif
