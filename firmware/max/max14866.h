//!
//! \file       max14866.h
//! \author     Abdelrahman Ali
//! \date       2025-01-06
//!
//! \brief      max14866 HV mux spi bit banging.
//!
//! Built only when -DMUX is set. The MCP4812 gain DAC declarations have moved
//! to dac.h (the DAC is always built).
//!

#ifndef MAX14866_H
#define MAX14866_H

//---------------------------------------------------------------------------
// INCLUDES
//---------------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/gpio.h"
#include "hardware/clocks.h"

//---------------------------------------------------------------------------
// CONSTANTS
//---------------------------------------------------------------------------

#define MAX14866_SPI_DIN 18
#define MAX14866_SPI_SCLK  19
#define MAX14866_SPI_LE   20
#define MAX14866_SPI_SET   21
#define MAX14866_SPI_CLR   28

#define MAX14866_CLK   2000000

/* Longest daisy chain max14866_write_chain() accepts. */
#define MAX14866_MAX_CHAIN 16u

//---------------------------------------------------------------------------
// MAX INIT FUNCTION
//---------------------------------------------------------------------------
void max14866_init();

//---------------------------------------------------------------------------
// MAX WRITE FUNCTION
//---------------------------------------------------------------------------
void max14866_write(uint16_t data);

//---------------------------------------------------------------------------
// MAX DAISY-CHAIN WRITE FUNCTION
//---------------------------------------------------------------------------
// Shift one 16-bit word into each of `count` daisy-chained MAX14866
// (DOUT -> DIN, shared SCLK/LE) and latch them all with a single LE pulse.
// words[i] is for device i, device 0 being the one wired to the Pico, so the
// words are shifted from the last device's down to device 0's. Blocks for
// about 16 us per device plus the LE pulse. False if count is 0 or above
// MAX14866_MAX_CHAIN.
bool max14866_write_chain(const uint16_t *words, uint32_t count);

//---------------------------------------------------------------------------
// MAX SET FUNCTION
//---------------------------------------------------------------------------
void max14866_set(const char *input);

//---------------------------------------------------------------------------
// MAX CLEAR FUNCTION
//---------------------------------------------------------------------------
void max14866_clear(const char *input);

//---------------------------------------------------------------------------
// MAX MAIN FUNCTION
//---------------------------------------------------------------------------
void max14866(const char *input);

//---------------------------------------------------------------------------
// END OF FILE
//---------------------------------------------------------------------------

#endif
