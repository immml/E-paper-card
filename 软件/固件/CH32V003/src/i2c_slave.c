/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Interrupt-driven hardware I2C1 slave on the default PC1/PC2 mapping.
 * The default pin mapping and address 0x2A are assumptions pending schematic
 * and board verification; see README.md. */
#include "ch32fun.h"
#include "board.h"
#include "i2c_slave.h"

#define BUFFER_SIZE 73u

static volatile uint8_t rx_buffer[BUFFER_SIZE];
static volatile uint8_t rx_length;
static volatile uint8_t rx_ready_length;
static volatile bool rx_ready;
static volatile uint8_t tx_buffer[BUFFER_SIZE];
static volatile uint8_t tx_length;
static volatile uint8_t tx_position;

void i2c_slave_init(void)
{
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOC;
    RCC->APB1PCENR |= RCC_APB1Periph_I2C1;

    funPinMode(PIN_BUS_SCL, GPIO_Speed_50MHz | GPIO_CNF_OUT_OD_AF);
    funPinMode(PIN_BUS_SDA, GPIO_Speed_50MHz | GPIO_CNF_OUT_OD_AF);

    I2C1->CTLR1 = 0;
    I2C1->CTLR2 = (uint16_t)(FUNCONF_SYSTEM_CORE_CLOCK / 1000000u);
    I2C1->OADDR1 = (uint16_t)(LOS_SLAVE_ADDRESS << 1);
    I2C1->OADDR2 = 0;
    I2C1->CKCFGR = (uint16_t)((FUNCONF_SYSTEM_CORE_CLOCK / 1000000u) / 2u);
    I2C1->CTLR1 = I2C_CTLR1_ACK | I2C_CTLR1_PE;
    I2C1->CTLR2 = (uint16_t)(FUNCONF_SYSTEM_CORE_CLOCK / 1000000u) |
                  I2C_CTLR2_ITEVTEN | I2C_CTLR2_ITBUFEN | I2C_CTLR2_ITERREN;

    NVIC_EnableIRQ(I2C1_EV_IRQn);
    NVIC_EnableIRQ(I2C1_ER_IRQn);
}

void I2C1_EV_IRQHandler(void) __attribute__((interrupt));
void I2C1_EV_IRQHandler(void)
{
    uint16_t status = I2C1->STAR1;
    uint16_t status2 = I2C1->STAR2;

    if (status & I2C_STAR1_ADDR) {
        if (status2 & I2C_STAR2_TRA) {
            tx_position = 0;
        } else {
            rx_length = 0;
        }
    }
    if (status & I2C_STAR1_RXNE) {
        uint8_t value = (uint8_t)I2C1->DATAR;
        if (rx_length < BUFFER_SIZE) {
            rx_buffer[rx_length++] = value;
        }
    }
    if (status & I2C_STAR1_TXE) {
        if (tx_position < tx_length) {
            I2C1->DATAR = tx_buffer[tx_position++];
        } else {
            I2C1->DATAR = 0;
        }
    }
    if (status & I2C_STAR1_STOPF) {
        I2C1->CTLR1 = I2C_CTLR1_ACK | I2C_CTLR1_PE;
    I2C1->CTLR2 = (uint16_t)(FUNCONF_SYSTEM_CORE_CLOCK / 1000000u) |
                  I2C_CTLR2_ITEVTEN | I2C_CTLR2_ITBUFEN | I2C_CTLR2_ITERREN;
        if (rx_length > 0 && !rx_ready) {
            rx_ready_length = rx_length;
            rx_ready = true;
        }
        tx_length = 0;
    }
}

void I2C1_ER_IRQHandler(void) __attribute__((interrupt));
void I2C1_ER_IRQHandler(void)
{
    I2C1->STAR1 = 0;
    I2C1->CTLR1 = I2C_CTLR1_ACK | I2C_CTLR1_PE;
    I2C1->CTLR2 = (uint16_t)(FUNCONF_SYSTEM_CORE_CLOCK / 1000000u) |
                  I2C_CTLR2_ITEVTEN | I2C_CTLR2_ITBUFEN | I2C_CTLR2_ITERREN;
    rx_length = 0;
    tx_length = 0;
}

bool i2c_slave_take_request(uint8_t *request, uint8_t capacity, uint8_t *length)
{
    if (!rx_ready) {
        return false;
    }
    uint8_t ready_length = rx_ready_length;
    uint8_t count = ready_length < capacity ? ready_length : capacity;
    for (uint8_t i = 0; i < count; ++i) {
        request[i] = rx_buffer[i];
    }
    *length = count;
    rx_length = 0;
    rx_ready_length = 0;
    rx_ready = false;
    return true;
}

void i2c_slave_set_response(const uint8_t *response, uint8_t length)
{
    uint8_t count = length < BUFFER_SIZE ? length : BUFFER_SIZE;
    for (uint8_t i = 0; i < count; ++i) {
        tx_buffer[i] = response[i];
    }
    tx_length = count;
    tx_position = 0;
}
