//!
//! \file       max14866.c
//! \author     Abdelrahman Ali
//! \date       2025-01-06
//!
//! \brief      max14866 HV mux spi bit banging.
//!
//! Built only when -DMUX is set (the MAX14866 is a plug-in module board on the
//! pulse-echo board). The MCP4812 gain DAC that used to live here has moved to
//! dac.c so it is always available regardless of the MUX flag.
//!

//---------------------------------------------------------------------------
// INCLUDES
//---------------------------------------------------------------------------

#include "max14866.h"

#include "max14866.pio.h"


PIO pio_max;
uint sm4;

//---------------------------------------------------------------------------
// MAX INIT FUNCTION
//---------------------------------------------------------------------------
void max14866_init()
{
    pio_max = pio1;
    // Claim an unused PIO1 SM instead of hardcoding sm0: the shared pulser
    // (u4rk_acquisition_init) claims pio1 sm0/sm1 first, so a hardcoded sm0 here
    // would clobber the pulser drive SM and kill the transmit pulse.
    sm4 = pio_claim_unused_sm(pio_max, true);
    uint offset = pio_add_program(pio_max, &max14866_program);
    max14866_program_init(pio_max, sm4, offset, MAX14866_SPI_DIN, MAX14866_SPI_SCLK, MAX14866_CLK);
    gpio_init(MAX14866_SPI_LE);
    gpio_init(MAX14866_SPI_SET);
    gpio_init(MAX14866_SPI_CLR);
    gpio_set_dir(MAX14866_SPI_LE, GPIO_OUT);
    gpio_set_dir(MAX14866_SPI_SET, GPIO_OUT);
    gpio_set_dir(MAX14866_SPI_CLR, GPIO_OUT);
    gpio_put(MAX14866_SPI_SET, 0);
    gpio_put(MAX14866_SPI_CLR, 0);
    gpio_put(MAX14866_SPI_LE, 1);
}

//---------------------------------------------------------------------------
// MAX WRITE FUNCTION
//---------------------------------------------------------------------------
void max14866_write(uint16_t data)
{
    max14866_wait_idle(pio_max, sm4);
    gpio_put(MAX14866_SPI_LE, 0);
    sleep_us(10);
    gpio_put(MAX14866_SPI_LE, 1);
    max14866_put(pio_max, sm4, data);
    max14866_wait_idle(pio_max, sm4);
    gpio_put(MAX14866_SPI_LE, 0);
    sleep_us(10);
    gpio_put(MAX14866_SPI_LE, 1);
}

//---------------------------------------------------------------------------
// MAX DAISY-CHAIN WRITE FUNCTION
//---------------------------------------------------------------------------
bool max14866_write_chain(const uint16_t *words, uint32_t count)
{
    if (words == NULL || count == 0u || count > MAX14866_MAX_CHAIN) {
        return false;
    }
    max14866_wait_idle(pio_max, sm4);
    // The first word shifted in ends up furthest down the chain: send the
    // last device's word first. The program shifts MSB first with a 16-bit
    // autopull, so each word goes in the top half of the FIFO entry.
    for (uint32_t i = count; i-- > 0u;) {
        pio_sm_put_blocking(pio_max, sm4, (uint32_t)words[i] << 16);
    }
    max14866_wait_idle(pio_max, sm4);
    // One LE pulse latches every device at once (same width as
    // max14866_write).
    gpio_put(MAX14866_SPI_LE, 0);
    busy_wait_us_32(10);
    gpio_put(MAX14866_SPI_LE, 1);
    return true;
}

//---------------------------------------------------------------------------
// MAX SET FUNCTION
//---------------------------------------------------------------------------
void max14866_set(const char *input) {
    gpio_put(MAX14866_SPI_SET, 1);
    sleep_us(5);
    gpio_put(MAX14866_SPI_SET, 0);
}

//---------------------------------------------------------------------------
// MAX CLEAR FUNCTION
//---------------------------------------------------------------------------
void max14866_clear(const char *input) {
    gpio_put(MAX14866_SPI_CLR, 1);
    sleep_us(5);
    gpio_put(MAX14866_SPI_CLR, 0);
}

//---------------------------------------------------------------------------
// MAX MAIN FUNCTION
//---------------------------------------------------------------------------
void max14866(const char *input)
{
    uint16_t data = (uint16_t)strtol(input, NULL, 16);
    printf("MAX14866 writing started\n");
    max14866_write(data);
    printf("MAX14866 writing ended\n");
}

//---------------------------------------------------------------------------
// END OF FILE
//---------------------------------------------------------------------------
