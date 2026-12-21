#include "StripFrame.h"
#include <driver/spi_master.h>
#include <esp_attr.h>

namespace lamp {
static spi_device_handle_t strip;
static DMA_ATTR uint8_t data[kFrameSize] __attribute__((aligned(4)));

bool stripBegin() {
    spi_bus_config_t bus{};
    bus.mosi_io_num = 10;
    bus.miso_io_num = bus.sclk_io_num = -1;
    bus.quadwp_io_num = bus.quadhd_io_num = -1;
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = kFrameSize;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO)!=ESP_OK) return false;
    spi_device_interface_config_t dev{};
    dev.clock_speed_hz = 2400000;
    dev.spics_io_num = -1;
    dev.queue_size = 1;
    dev.flags = SPI_DEVICE_HALFDUPLEX;
    return spi_bus_add_device(SPI2_HOST, &dev, &strip)==ESP_OK;
}

bool stripSend(const Rgb* pixels, uint8_t count, unsigned budget) {
    // Sayı azaltılınca önce eski çubuğun kalan kısmını bir kez söndür.
    static uint8_t onceki = 64;
    size_t n = encode(pixels, count > onceki ? count : onceki, data, budget);
    if (!n) return false;
    spi_transaction_t tx{};
    tx.length = n * 8;
    tx.tx_buffer = data;
    if (spi_device_transmit(strip, &tx) != ESP_OK) return false;
    onceki = count;
    return true;
}
} // namespace lamp
