/** @file   target.h
    @author M. P. Hayes, UCECE
    @date   12 February 2018
    @brief
*/
#ifndef TARGET_H
#define TARGET_H

#include "mat91lib.h"

/* This is for the carhat (chart) board configured as a racer!  */

/* System clocks  */
#define F_XTAL 12.00e6
#define MCU_PLL_MUL 16
#define MCU_PLL_DIV 1

#define MCU_USB_DIV 2
/* 192 MHz  */
#define F_PLL (F_XTAL / MCU_PLL_DIV * MCU_PLL_MUL)
/* 96 MHz  */
#define F_CPU (F_PLL / 2)

/* TWI  */
#define TWI_TIMEOUT_US_DEFAULT 10000

/* USB  */
#define USB_VBUS_PIO PA5_PIO
#define USB_CURRENT_MA 500


/* LEDs  */
#define LED_ERROR_PIO PA1_PIO
#define LED_STATUS_PIO PA3_PIO
#define LED_STATUS_2_PIO PA0_PIO
#define LED_ACTIVE 0

/* General  */
#define BUMPER_PIO PA7_PIO
#define IR_IN_PIO PA20_PIO
#define MCU_BATT_IN PB1_PIO

/* Button  */
#define BUTTON_PIO PA22_PIO
#define BUTTON_2_PIO PA21_PIO

/* IR */
#define IR_RC5_RX_PIO PA20_PIO
#define IR_SIRC_RX_PIO PA20_PIO


/* H-bridges   */
#define MOTOR_LEFT_A_PWM_PIO PA25_PIO
#define MOTOR_LEFT_B_PWM_PIO PA24_PIO
#define MOTOR_RIGHT_A_PWM_PIO PA23_PIO
#define MOTOR_RIGHT_B_PWM_PIO PA17_PIO

#define MOTOR_SLEEP_PIO PA8_PIO
#define MOTOR_FAULT_PIO PA9_PIO

/* Radio  */
#define RADIO_CS_PIO PA11_PIO
#define RADIO_CE_PIO PA9_PIO
#define RADIO_IRQ_PIO PA15_PIO

#define RADIO_CH1_PIO PB14_PIO
#define RADIO_CH2_PIO PB13_PIO
#define RADIO_CH3_PIO PB3_PIO
#define RADIO_CH4_PIO PB2_PIO


/* LED tape  */
#define LEDTAPE_PIO PA18_PIO

#define BATTERY_ADC_CHANNEL ADC_CHANNEL_5

#endif /* TARGET_H  */
