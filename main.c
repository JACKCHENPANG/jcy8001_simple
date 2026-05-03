/*
 * JCY8001 Modbus RTU Firmware v2.0
 * CP2102 connects to USART2 (PA2=TX, PA3=RX)
 * Supports: FC01, FC03, FC04, FC06
 */

#include <stdint.h>

#define RCC_BASE     0x40021000
#define RCC_CR       (*(volatile unsigned *)(RCC_BASE + 0x00))
#define RCC_APB1ENR  (*(volatile unsigned *)(RCC_BASE + 0x1C))
#define RCC_APB2ENR  (*(volatile unsigned *)(RCC_BASE + 0x18))

#define GPIOA_BASE   0x40010800
#define GPIOA_CRL    (*(volatile unsigned *)(GPIOA_BASE + 0x00))

#define USART2_BASE  0x40004400
#define USART2_SR   (*(volatile unsigned *)(USART2_BASE + 0x00))
#define USART2_DR   (*(volatile unsigned *)(USART2_BASE + 0x04))
#define USART2_BRR  (*(volatile unsigned *)(USART2_BASE + 0x08))
#define USART2_CR1  (*(volatile unsigned *)(USART2_BASE + 0x0C))

/* JCY8001 registers */
volatile uint16_t jcy_ch_count;
volatile uint16_t jcy_version;
volatile uint16_t jcy_temp;
volatile uint16_t jcy_voltage;
volatile uint16_t jcy_status;
volatile uint16_t jcy_zm_freq;
volatile uint16_t jcy_zm_avg;
/* Version & Git info */
volatile uint16_t jcy_fw_version;    /* 0x3E02: Firmware version (e.g. 0x0200 = v2.0) */
volatile uint16_t jcy_git_rev;       /* 0x3E03: Git commit short rev */
volatile uint16_t jcy_build_date;    /* 0x3E04: Build date MMDD */

static void init_registers(void) {
    jcy_ch_count = 1;
    jcy_version = 0x0002;
    jcy_temp = 250;
    jcy_voltage = 6000;
    jcy_status = 0x0003;
    jcy_zm_freq = 40;
    jcy_zm_avg = 10;
    jcy_fw_version = 0x0200;  /* v2.0 */
    jcy_git_rev = 0x0001;     /* Git rev 1 */
    jcy_build_date = 0x0503; /* May 03 */
}

static uint16_t get_reg(uint16_t addr) {
    switch (addr) {
        case 0x3E00: return jcy_ch_count;
        case 0x3E01: return jcy_version;
        case 0x3E02: return jcy_fw_version;
        case 0x3E03: return jcy_git_rev;
        case 0x3E04: return jcy_build_date;
        case 0x3300: return jcy_temp;
        case 0x3340: return jcy_voltage;
        case 0x3380: return jcy_status;
        case 0x4000: return jcy_zm_freq;
        case 0x4040: return jcy_zm_avg;
        default:     return 0x1234;
    }
}

static void set_reg(uint16_t addr, uint16_t val) {
    switch (addr) {
        case 0x3E00: jcy_ch_count = val; break;
        case 0x3E01: jcy_version = val; break;
        case 0x3E02: jcy_fw_version = val; break;
        case 0x3E03: jcy_git_rev = val; break;
        case 0x3E04: jcy_build_date = val; break;
        case 0x3300: jcy_temp = val; break;
        case 0x3340: jcy_voltage = val; break;
        case 0x3380: jcy_status = val; break;
        case 0x4000: jcy_zm_freq = val; break;
        case 0x4040: jcy_zm_avg = val; break;
    }
}

/* Modbus response buffer */
uint8_t tx_buf[256];
uint16_t tx_len;

/* CRC16 Modbus */
static uint16_t crc16(const uint8_t *data, uint16_t len) {
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            crc = (crc & 1) ? ((crc >> 1) ^ 0xA001) : (crc >> 1);
        }
    }
    return crc;
}

/* Forward declaration */
static void usart2_send(unsigned char c);

/* Send response */
static void modbus_reply(const uint8_t *data, uint16_t len) {
    uint16_t crc = crc16(data, len);
    for (uint16_t i = 0; i < len; i++) usart2_send(data[i]);
    usart2_send(crc & 0xFF);
    usart2_send(crc >> 8);
}

/* FC01: Read Coils */
static void fc01_read_coil(uint8_t *rx, uint16_t rxlen) {
    uint16_t addr = (rx[2] << 8) | rx[3];
    uint16_t count = (rx[4] << 8) | rx[5];
    tx_buf[0] = 0x01;  // Slave addr
    tx_buf[1] = 0x01;  // Function code
    tx_buf[2] = (count + 7) / 8;  // Byte count
    uint8_t *p = &tx_buf[3];
    for (uint16_t i = 0; i < count; i++) {
        if (i % 8 == 0) *p = 0;
        uint16_t coil_addr = addr + i;
        if (coil_addr == 0) *p |= 0x01;  // Coil 0 = ON
        if (i % 8 == 7) p++;
    }
    modbus_reply(tx_buf, 3 + tx_buf[2]);
}

/* FC03: Read Holding Registers */
static void fc03_read_holding(uint8_t *rx, uint16_t rxlen) {
    uint16_t addr = (rx[2] << 8) | rx[3];
    uint16_t count = (rx[4] << 8) | rx[5];
    tx_buf[0] = 0x01;
    tx_buf[1] = 0x03;
    tx_buf[2] = count * 2;
    uint8_t *p = &tx_buf[3];
    for (uint16_t i = 0; i < count; i++) {
        uint16_t val = get_reg(addr + i);
        *p++ = val >> 8;
        *p++ = val & 0xFF;
    }
    modbus_reply(tx_buf, 3 + count * 2);
}

/* FC04: Read Input Registers */
static void fc04_read_input(uint8_t *rx, uint16_t rxlen) {
    uint16_t addr = (rx[2] << 8) | rx[3];
    uint16_t count = (rx[4] << 8) | rx[5];
    tx_buf[0] = 0x01;
    tx_buf[1] = 0x04;
    tx_buf[2] = count * 2;
    uint8_t *p = &tx_buf[3];
    for (uint16_t i = 0; i < count; i++) {
        uint16_t val = get_reg(addr + i);
        *p++ = val >> 8;
        *p++ = val & 0xFF;
    }
    modbus_reply(tx_buf, 3 + count * 2);
}

/* FC06: Write Single Register */
static void fc06_write_reg(uint8_t *rx, uint16_t rxlen) {
    uint16_t addr = (rx[2] << 8) | rx[3];
    uint16_t val = (rx[4] << 8) | rx[5];
    set_reg(addr, val);
    modbus_reply(rx, 6);  // Echo back the command
}

/* Process Modbus command */
static void process_modbus(uint8_t *rx, uint16_t rxlen) {
    if (rxlen < 8) return;
    if (rx[0] != 0x01) return;  // Only slave addr 1

    uint16_t crc = crc16(rx, rxlen - 2);
    uint16_t rx_crc = rx[rxlen - 2] | (rx[rxlen - 1] << 8);
    if (crc != rx_crc) return;  // CRC error

    switch (rx[1]) {
        case 0x01: fc01_read_coil(rx, rxlen); break;
        case 0x03: fc03_read_holding(rx, rxlen); break;
        case 0x04: fc04_read_input(rx, rxlen); break;
        case 0x06: fc06_write_reg(rx, rxlen); break;
        default:  // Exception: illegal function
            tx_buf[0] = 0x01;
            tx_buf[1] = rx[1] | 0x80;
            tx_buf[2] = 0x01;  // Illegal function
            modbus_reply(tx_buf, 3);
    }
}

/* Ring buffer for reception */
#define RX_BUF_SIZE 256
uint8_t rx_buf[RX_BUF_SIZE];
uint16_t rx_head = 0, rx_tail = 0;

static void usart2_send(unsigned char c) {
    while (!(USART2_SR & (1<<7)));
    USART2_DR = c;
}

static uint8_t usart2_recv(void) {
    while (!(USART2_SR & (1<<5)));
    return USART2_DR;
}

static void usart2_isr(void) {
    if (USART2_SR & (1<<5)) {  // RXNE
        rx_buf[rx_head] = USART2_DR;
        rx_head = (rx_head + 1) % RX_BUF_SIZE;
    }
}

int main(void) {
    // HSI 8MHz
    while (!(RCC_CR & 2));

    // Enable clocks
    RCC_APB2ENR = 0x00000005;   // AFIO + GPIOA
    RCC_APB1ENR = 0x00020000;   // USART2

    // Initialize registers
    init_registers();

    // PA2=USART2_TX (AF PP), PA3=USART2_RX (Input)
    GPIOA_CRL = (GPIOA_CRL & ~0xFFFF) | 0x00004B04;

    // USART2 @ 115200, PCLK1 = 8MHz
    USART2_BRR = 0x00000045;
    USART2_CR1 = 0x0000200C;  // UE + TE + RE

    // Send startup message
    usart2_send('O'); usart2_send('K'); usart2_send('\r'); usart2_send('\n');

    // Main loop - simple approach
    uint8_t frame_buf[8];
    uint8_t frame_idx = 0;
    uint32_t idle_count = 0;

    while (1) {
        // Check for received byte
        if (USART2_SR & (1<<5)) {
            uint8_t c = USART2_DR;
            if (frame_idx < 8) {
                frame_buf[frame_idx++] = c;
            }
            idle_count = 0;  // Reset idle counter
        } else {
            // No byte received this iteration
            idle_count++;
            // When idle for ~1ms worth of iterations, process frame
            if (frame_idx >= 8 && idle_count > 1000) {
                process_modbus(frame_buf, frame_idx);
                frame_idx = 0;
            }
        }
    }
}
