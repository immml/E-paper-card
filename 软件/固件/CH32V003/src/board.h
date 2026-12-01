/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Pin map from 硬件/设计文件/PCB数据/网络表_2026-11-20.enet. No board-level
 * electrical verification has been performed. */
#ifndef LOS_BOARD_H
#define LOS_BOARD_H

#define PIN_KEY1    PD0
#define PIN_KEY2    PA2
#define PIN_KEY3    PA1
#define PIN_KEY4    PD7
#define PIN_KPOWER  PD4

#define PIN_MOTOR   PC0
#define PIN_RGB     PC7

#define PIN_ESP_EN  PD3  /* through Q4 */
#define PIN_ESP_BOOT PC3 /* through Q3, pulls GPIO0 low */
#define PIN_SWIO    PD1

#define PIN_BUS_SDA PC1
#define PIN_BUS_SCL PC2
#define PIN_PMIC_SDA PC4
#define PIN_PMIC_SCL PC5

#define PIN_ACCEL_INT1 PD6
#define PIN_ACCEL_INT2 PD5

#endif
