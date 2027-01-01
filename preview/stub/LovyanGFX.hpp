// The panel driver is not used on the PC; renderer.h only pulls it in.
#pragma once
#define SPI2_HOST 1
#define SPI_DMA_CH_AUTO 3
namespace lgfx {
struct Bus_SPI { struct C { int spi_host, spi_mode, freq_write, freq_read, dma_channel, pin_sclk, pin_mosi, pin_miso, pin_dc; bool spi_3wire, use_lock; } c; C config() { return c; } void config(C) {} };
struct Panel_ST7789 { struct C { int pin_cs, pin_rst, pin_busy, panel_width, panel_height, offset_x, offset_y, offset_rotation; bool readable, invert, rgb_order, dlen_16bit, bus_shared; } c; C config() { return c; } void config(C) {} void setBus(Bus_SPI*) {} };
struct LGFX_Device { void setPanel(Panel_ST7789*) {} };
}
