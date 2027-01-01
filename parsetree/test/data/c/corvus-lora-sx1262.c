#include "cpl_radio.h"

#include <string.h>

#include "corvus_board.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// SX1262 command set (subset). See the Semtech SX1261/2 datasheet.
#define CMD_SET_SLEEP 0x84
#define CMD_SET_STANDBY 0x80
#define CMD_SET_TX 0x83
#define CMD_SET_RX 0x82
#define CMD_SET_RF_FREQ 0x86
#define CMD_SET_PA_CONFIG 0x95
#define CMD_SET_PACKET_TYPE 0x8A
#define CMD_SET_TX_PARAMS 0x8E
#define CMD_SET_MOD_PARAMS 0x8B
#define CMD_SET_PACKET_PARAMS 0x8C
#define CMD_SET_BUF_BASE 0x8F
#define CMD_WRITE_BUFFER 0x0E
#define CMD_READ_BUFFER 0x1E
#define CMD_WRITE_REG 0x0D
#define CMD_READ_REG 0x1D
#define CMD_SET_DIO_IRQ 0x08
#define CMD_GET_IRQ 0x12
#define CMD_CLR_IRQ 0x02
#define CMD_GET_RX_BUF_STATUS 0x13
#define CMD_GET_PACKET_STATUS 0x14
#define CMD_SET_DIO2_RF 0x9D
#define CMD_SET_DIO3_TCXO 0x97
#define CMD_CALIBRATE 0x89
#define CMD_CALIBRATE_IMAGE 0x98
#define CMD_SET_REGULATOR 0x96

#define IRQ_TX_DONE 0x0001
#define IRQ_RX_DONE 0x0002
#define IRQ_CRC_ERR 0x0040
#define IRQ_PREAMBLE 0x0004
#define IRQ_HEADER_VALID 0x0010
#define IRQ_HEADER_ERR 0x0020
#define IRQ_TIMEOUT 0x0200

#define REG_RXGAIN 0x08AC
#define REG_LORA_SYNC_MSB 0x0740

static const char* TAG = "sx1262";
static spi_device_handle_t s_spi;

// What the receiver saw and what it was set to, for the console.
static radio_stats_t s_stats;
static int8_t s_power_dbm;
static int8_t s_power_max_dbm;
static bool s_boost = true;
// True during the single reception a CAD detection starts (CAD_RX). It ends
// in standby, so continuous receive is restarted then.
static bool s_rx_single = false;
static TickType_t s_rx_single_tick = 0;

static void wait_busy(void) {
  for (int i = 0; i < 1000; ++i) {
    if (gpio_get_level(PIN_LORA_BUSY) == 0) return;
    esp_rom_delay_us(100);
  }
  ESP_LOGW(TAG, "BUSY stuck high");
}

// Write a command: opcode followed by n parameter bytes.
static void sx_cmd(uint8_t opcode, const uint8_t* params, size_t n) {
  uint8_t tx[16];
  tx[0] = opcode;
  if (n) memcpy(tx + 1, params, n);
  spi_transaction_t t = {.length = (1 + n) * 8, .tx_buffer = tx};
  wait_busy();
  spi_device_polling_transmit(s_spi, &t);
}

// Read a command's response: opcode, then a status byte, then n data bytes.
static void sx_read(uint8_t opcode, uint8_t* out, size_t n) {
  uint8_t tx[16] = {0}, rx[16] = {0};
  tx[0] = opcode;
  spi_transaction_t t = {.length = (2 + n) * 8, .tx_buffer = tx, .rx_buffer = rx};
  wait_busy();
  spi_device_polling_transmit(s_spi, &t);
  memcpy(out, rx + 2, n);  // rx[1] is the status byte
}

static void sx_write_reg(uint16_t addr, const uint8_t* data, size_t n) {
  uint8_t tx[16];
  tx[0] = CMD_WRITE_REG;
  tx[1] = addr >> 8;
  tx[2] = addr & 0xFF;
  memcpy(tx + 3, data, n);
  spi_transaction_t t = {.length = (3 + n) * 8, .tx_buffer = tx};
  wait_busy();
  spi_device_polling_transmit(s_spi, &t);
}

static void sx_write_buffer(uint8_t offset, const uint8_t* data, size_t n) {
  uint8_t tx[260];
  tx[0] = CMD_WRITE_BUFFER;
  tx[1] = offset;
  memcpy(tx + 2, data, n);
  spi_transaction_t t = {.length = (2 + n) * 8, .tx_buffer = tx};
  wait_busy();
  spi_device_polling_transmit(s_spi, &t);
}

static void sx_read_buffer(uint8_t offset, uint8_t* out, size_t n) {
  uint8_t tx[260] = {0}, rx[260] = {0};
  tx[0] = CMD_READ_BUFFER;
  tx[1] = offset;
  spi_transaction_t t = {.length = (3 + n) * 8, .tx_buffer = tx, .rx_buffer = rx};
  wait_busy();
  spi_device_polling_transmit(s_spi, &t);
  memcpy(out, rx + 3, n);  // opcode, offset, status, then data
}

static uint16_t get_irq(void) {
  uint8_t s[2];
  sx_read(CMD_GET_IRQ, s, 2);
  return (uint16_t)((s[0] << 8) | s[1]);
}
static void clear_irq(uint16_t mask) {
  uint8_t p[2] = {(uint8_t)(mask >> 8), (uint8_t)mask};
  sx_cmd(CMD_CLR_IRQ, p, 2);
}
static void standby_rc(void) {
  uint8_t p = 0x00;
  sx_cmd(CMD_SET_STANDBY, &p, 1);
}
static void set_dio_irq(uint16_t mask) {
  uint8_t p[8] = {(uint8_t)(mask >> 8), (uint8_t)mask,
                  (uint8_t)(mask >> 8), (uint8_t)mask, 0, 0, 0, 0};
  sx_cmd(CMD_SET_DIO_IRQ, p, 8);  // routed to DIO1
}
static void set_packet_params(uint8_t payload_len) {
  uint8_t p[6] = {0x00, 0x08, 0x00, payload_len, 0x01, 0x00};
  // preamble 8, explicit header, len, CRC on, standard IQ
  sx_cmd(CMD_SET_PACKET_PARAMS, p, 6);
}

bool radio_init(uint32_t freq_hz, uint8_t sf, uint8_t bw_reg, uint8_t cr,
                int8_t power_dbm, uint8_t sync_word) {
  gpio_config_t out = {.pin_bit_mask = 1ULL << PIN_LORA_RST, .mode = GPIO_MODE_OUTPUT};
  gpio_config(&out);
  gpio_config_t in = {.pin_bit_mask = (1ULL << PIN_LORA_BUSY) | (1ULL << PIN_LORA_DIO1),
                      .mode = GPIO_MODE_INPUT};
  gpio_config(&in);

  // The board owns the bus: on the T-Deck the display and SD card share it,
  // and only one initialiser may run.
  if (!corvus_board_spi_init()) {
    ESP_LOGE(TAG, "spi bus init failed");
    return false;
  }
  spi_device_interface_config_t dev = {
      .clock_speed_hz = 8 * 1000 * 1000,
      .mode = 0,
      .spics_io_num = PIN_LORA_NSS,
      .queue_size = 1,
  };
  if (spi_bus_add_device(corvus_board_spi_host(), &dev, &s_spi) != ESP_OK) {
    ESP_LOGE(TAG, "spi add device failed");
    return false;
  }

  gpio_set_level(PIN_LORA_RST, 0);
  vTaskDelay(pdMS_TO_TICKS(2));
  gpio_set_level(PIN_LORA_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(5));
  wait_busy();

  standby_rc();
  uint8_t reg_dcdc = 0x01;
  sx_cmd(CMD_SET_REGULATOR, &reg_dcdc, 1);  // DC-DC

  // TCXO on DIO3 at 1.8 V (0x02), 5 ms startup (320 * 15.625 us). A board
  // with no TCXO, or one at another voltage, has no RF with these values.
  uint8_t tcxo[4] = {0x02, 0x00, 0x01, 0x40};
  sx_cmd(CMD_SET_DIO3_TCXO, tcxo, 4);
  uint8_t cal_all = 0x7F;
  sx_cmd(CMD_CALIBRATE, &cal_all, 1);  // recalibrate after enabling TCXO
  vTaskDelay(pdMS_TO_TICKS(5));

  uint8_t dio2 = 0x01;
  sx_cmd(CMD_SET_DIO2_RF, &dio2, 1);  // DIO2 controls the RF switch

  uint8_t lora = 0x01;
  sx_cmd(CMD_SET_PACKET_TYPE, &lora, 1);

  uint32_t frf = (uint32_t)(((uint64_t)freq_hz << 25) / 32000000ULL);
  uint8_t f[4] = {(uint8_t)(frf >> 24), (uint8_t)(frf >> 16),
                  (uint8_t)(frf >> 8), (uint8_t)frf};
  sx_cmd(CMD_SET_RF_FREQ, f, 4);

  // Image calibration for 863-870 MHz.
  uint8_t img[2] = {0xD7, 0xDB};
  sx_cmd(CMD_CALIBRATE_IMAGE, img, 2);

  // PA config and TX power for the SX1262 (+22 dBm capable).
  uint8_t pa[4] = {0x04, 0x07, 0x00, 0x01};
  sx_cmd(CMD_SET_PA_CONFIG, pa, 4);
  uint8_t txp[2] = {(uint8_t)power_dbm, 0x04};  // power, ramp 200 us
  sx_cmd(CMD_SET_TX_PARAMS, txp, 2);
  s_power_dbm = power_dbm;
  s_power_max_dbm = power_dbm;

  uint8_t base[2] = {0x00, 0x00};
  sx_cmd(CMD_SET_BUF_BASE, base, 2);

  uint8_t mod[4] = {sf, bw_reg, cr, 0x00};  // LDRO off (SF9/125k)
  sx_cmd(CMD_SET_MOD_PARAMS, mod, 4);

  set_packet_params(255);

  // LoRa sync word: 0x12 becomes {0x14, 0x24}, the standard private value.
  uint8_t sw[2] = {(uint8_t)(0x14 | ((sync_word & 0xF0) >> 4)),
                   (uint8_t)(0x04 | ((sync_word & 0x0F) << 4))};
  sx_write_reg(REG_LORA_SYNC_MSB, sw, 2);

  ESP_LOGI(TAG, "SX1262 init: %lu Hz sf%u bw=0x%02x cr=0x%02x %ddBm sync=0x%02x",
           (unsigned long)freq_hz, sf, bw_reg, cr, power_dbm, sync_word);
  return true;
}

// LoRa time on air in milliseconds for the fixed g3 profile (SF9, BW125, CR4/5,
// 8-symbol preamble, explicit header, CRC on). Bounds the chip's TX timeout
// and the software deadline.
static uint32_t airtime_ms_for(uint8_t len) {
  const uint32_t tsym_us = 4096;  // (1 << 9) * 1e6 / 125000
  int32_t num = 8 * (int32_t)len - 4 * 9 + 28 + 16;
  if (num < 0) num = 0;
  const int32_t blocks = (num + 35) / 36;  // ceil(num / (4 * SF))
  const uint32_t symbols = 8 + (uint32_t)blocks * 5;
  const uint64_t preamble_us = (uint64_t)49 * tsym_us / 4;  // 12.25 symbols
  return (uint32_t)((preamble_us + (uint64_t)symbols * tsym_us + 999) / 1000);
}

// A transmission in progress, and the tick it must have ended by. Start and
// poll (v5 architecture 7): the main loop never waits out the airtime.
static bool s_tx_active = false;
static TickType_t s_tx_deadline = 0;

static void tx_finish(void) {
  // Standby and PA off before anything else: the PA is never left live.
  standby_rc();
  corvus_board_fem_tx(false);
  clear_irq(0xFFFF);
  s_tx_active = false;
}

bool radio_send_start(const uint8_t* data, uint8_t len) {
  if (s_tx_active) return false;
  standby_rc();
  s_rx_single = false;
  corvus_board_fem_tx(true);  // the V4's front end to its PA (no-op elsewhere)
  ++s_stats.tx;
  set_packet_params(len);
  sx_write_buffer(0, data, len);
  clear_irq(0xFFFF);
  set_dio_irq(IRQ_TX_DONE | IRQ_TIMEOUT);

  // Always arm the chip's own TX timeout: with zero ("none") a missed TxDone
  // leaves the PA keyed, a regulatory breach and the way a PA dies. Units are
  // 15.625 us (64 per ms); the limit is twice the airtime plus 100 ms.
  const uint32_t expected_ms = airtime_ms_for(len);
  const uint32_t limit_ms = expected_ms * 2 + 100;
  const uint32_t units = limit_ms * 64;
  uint8_t t[3] = {(uint8_t)(units >> 16), (uint8_t)(units >> 8), (uint8_t)units};
  sx_cmd(CMD_SET_TX, t, 3);
  s_tx_active = true;
  // A software bound beyond the chip's own, in case its timeout IRQ is missed.
  s_tx_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(limit_ms + 50);
  return true;
}

int radio_send_poll(void) {
  if (!s_tx_active) return RADIO_TX_IDLE;
  const uint16_t irq = get_irq();
  if (irq & IRQ_TX_DONE) {
    tx_finish();
    return RADIO_TX_DONE;
  }
  if ((irq & IRQ_TIMEOUT) || (int32_t)(xTaskGetTickCount() - s_tx_deadline) >= 0) {
    tx_finish();
    return RADIO_TX_FAILED;
  }
  return RADIO_TX_BUSY;
}

bool radio_tx_active(void) { return s_tx_active; }

bool radio_send(const uint8_t* data, uint8_t len) {
  if (!radio_send_start(data, len)) return false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5));
    const int r = radio_send_poll();
    if (r == RADIO_TX_DONE) return true;
    if (r != RADIO_TX_BUSY) return false;
  }
}

// When HeaderValid was first seen for the frame now arriving, in ticks; 0
// when none is. Likewise PreambleDetected.
static TickType_t s_rx_header_tick = 0;
static TickType_t s_rx_preamble_tick = 0;

bool radio_rx_in_progress(void) {
  // A valid header with no RxDone yet: a frame is arriving, and standby (a
  // CAD, a transmission) would discard it. A full-size frame is 1.2 s at SF9.
  const uint16_t irq = get_irq();
  if (irq & (IRQ_RX_DONE | IRQ_CRC_ERR)) return false;  // arrived; poll_rx takes it
  if (irq & IRQ_HEADER_ERR) {
    clear_irq(IRQ_HEADER_ERR | IRQ_HEADER_VALID | IRQ_PREAMBLE);
    s_rx_header_tick = 0;
    s_rx_preamble_tick = 0;
    ++s_stats.header_err;
    return false;
  }
  const TickType_t now = xTaskGetTickCount();
  if (!(irq & IRQ_HEADER_VALID)) {
    // A preamble and no header yet: a frame is starting, and a CAD now would
    // lose it. Preamble and header take about 60 ms at SF9; a flag much
    // older than that with no header was noise.
    if (!(irq & IRQ_PREAMBLE)) return false;
    if (s_rx_preamble_tick == 0) s_rx_preamble_tick = now ? now : 1;
    if (now - s_rx_preamble_tick > pdMS_TO_TICKS(150)) {
      clear_irq(IRQ_PREAMBLE);
      s_rx_preamble_tick = 0;
      return false;
    }
    ++s_stats.cad_deferred;
    return true;
  }
  if (s_rx_header_tick == 0) s_rx_header_tick = now ? now : 1;
  // Longer than the largest frame could take: a lost RxDone, not a frame.
  if (now - s_rx_header_tick > pdMS_TO_TICKS(1500)) {
    clear_irq(IRQ_HEADER_VALID | IRQ_PREAMBLE);
    s_rx_header_tick = 0;
    s_rx_preamble_tick = 0;
    return false;
  }
  ++s_stats.cad_deferred;
  return true;
}

void radio_start_rx(void) {
  standby_rc();
  set_packet_params(255);
  uint8_t gain = s_boost ? 0x96 : 0x94;  // RX boosted gain, or power-saving
  sx_write_reg(REG_RXGAIN, &gain, 1);
  clear_irq(0xFFFF);
  // PreambleDetected, HeaderValid and HeaderErr are enabled for
  // radio_rx_in_progress(): flags are raised only for enabled interrupts.
  set_dio_irq(IRQ_RX_DONE | IRQ_CRC_ERR | IRQ_TIMEOUT | IRQ_PREAMBLE | IRQ_HEADER_VALID |
              IRQ_HEADER_ERR);
  s_rx_header_tick = 0;
  s_rx_preamble_tick = 0;
  s_rx_single = false;
  uint8_t rx[3] = {0xFF, 0xFF, 0xFF};  // continuous
  sx_cmd(CMD_SET_RX, rx, 3);
}

// CAD: listen for LoRa activity (spec 7.2). CadParams tuned for SF9/BW125.
#define CMD_SET_CAD_PARAMS 0x88
#define CMD_SET_CAD 0xC5
#define IRQ_CAD_DONE 0x0080
#define IRQ_CAD_DETECTED 0x0100

int16_t radio_rssi_inst(void) {
  uint8_t r[1];
  sx_read(0x15, r, 1);  // GetRssiInst
  return -(int16_t)r[0] / 2;
}

bool radio_channel_busy(void) {
  if (s_tx_active) return true;  // our own carrier
  ++s_stats.cad;
  standby_rc();
  // CAD_RX: on detection the chip goes straight into receive, so the detected
  // frame is received. CAD_ONLY ends in standby and loses it. The reception
  // times out after the longest frame's airtime, 1.5 s (units of 15.625 us).
  const uint32_t timeout = 1500u * 64u;
  uint8_t cad[7] = {0x02, 22, 10, 0x01, (uint8_t)(timeout >> 16), (uint8_t)(timeout >> 8),
                    (uint8_t)timeout};  // 2 symbols, detPeak 22, detMin 10, CAD_RX
  sx_cmd(CMD_SET_CAD_PARAMS, cad, 7);
  set_packet_params(255);
  uint8_t gain = s_boost ? 0x96 : 0x94;
  sx_write_reg(REG_RXGAIN, &gain, 1);
  clear_irq(0xFFFF);
  set_dio_irq(IRQ_CAD_DONE | IRQ_CAD_DETECTED | IRQ_RX_DONE | IRQ_CRC_ERR | IRQ_TIMEOUT |
              IRQ_PREAMBLE | IRQ_HEADER_VALID | IRQ_HEADER_ERR);
  s_rx_header_tick = 0;
  s_rx_preamble_tick = 0;
  sx_cmd(CMD_SET_CAD, NULL, 0);
  for (int i = 0; i < 40; ++i) {
    esp_rom_delay_us(500);
    uint16_t irq = get_irq();
    if (irq & IRQ_CAD_DONE) {
      const bool busy = (irq & IRQ_CAD_DETECTED) != 0;
      clear_irq(IRQ_CAD_DONE | IRQ_CAD_DETECTED);
      if (busy) {
        ++s_stats.cad_busy;
        s_rx_single = true;  // receiving now; poll_rx restarts continuous after
        s_rx_single_tick = xTaskGetTickCount();
      }
      return busy;
    }
  }
  clear_irq(0xFFFF);
  return false;
}

int radio_poll_rx(uint8_t* buf, uint8_t maxlen, int16_t* rssi_dbm, int8_t* snr_db) {
  // Deaf while transmitting, and the flags belong to the transmission.
  if (s_tx_active) return 0;
  uint16_t irq = get_irq();
  if (irq & IRQ_CRC_ERR) {
    clear_irq(0xFFFF);
    s_rx_header_tick = 0;
    s_rx_preamble_tick = 0;
    ++s_stats.crc_err;
    if (s_rx_single) radio_start_rx();
    return -1;
  }
  if (s_rx_single && !(irq & IRQ_RX_DONE)) {
    // The reception a CAD started found nothing, or failed its header, or
    // has outlived any frame: back to continuous receive.
    if ((irq & (IRQ_TIMEOUT | IRQ_HEADER_ERR)) ||
        xTaskGetTickCount() - s_rx_single_tick > pdMS_TO_TICKS(2000)) {
      if (irq & IRQ_HEADER_ERR) ++s_stats.header_err;
      radio_start_rx();
      return 0;
    }
  }
  if (!(irq & IRQ_RX_DONE)) return 0;
  s_rx_header_tick = 0;
  s_rx_preamble_tick = 0;
  ++s_stats.rx_ok;

  uint8_t st[2];
  sx_read(CMD_GET_RX_BUF_STATUS, st, 2);
  uint8_t len = st[0], ptr = st[1];
  if (len > maxlen) len = maxlen;
  sx_read_buffer(ptr, buf, len);

  uint8_t ps[3];
  sx_read(CMD_GET_PACKET_STATUS, ps, 3);
  if (rssi_dbm) *rssi_dbm = -(int16_t)ps[0] / 2;
  if (snr_db) *snr_db = (int8_t)ps[1] / 4;

  clear_irq(0xFFFF);
  if (s_rx_single) radio_start_rx();  // a single reception ends in standby
  return len;
}

radio_stats_t radio_stats(void) { return s_stats; }
void radio_stats_clear(void) { memset(&s_stats, 0, sizeof s_stats); }

int8_t radio_power(void) { return s_power_dbm; }
int8_t radio_power_max(void) { return s_power_max_dbm; }

bool radio_set_power(int8_t dbm) {
  // Only down from the board's built figure, which keeps a board with a
  // front end inside its ERP limit. -9 dBm is the SX1262's floor.
  if (dbm < -9 || dbm > s_power_max_dbm) return false;
  standby_rc();
  uint8_t txp[2] = {(uint8_t)dbm, 0x04};
  sx_cmd(CMD_SET_TX_PARAMS, txp, 2);
  s_power_dbm = dbm;
  radio_start_rx();
  return true;
}

bool radio_boost(void) { return s_boost; }
void radio_set_boost(bool on) {
  s_boost = on;
  radio_start_rx();
}

