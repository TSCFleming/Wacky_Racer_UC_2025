/** @file   target.h
    @author M. P. Hayes, UCECE
    @date   12 February 2018
    @brief
*/
#ifndef TARGET_H
#define TARGET_H

#include "mat91lib.h"

/* This is for the carhat (chart) board configured as a hat!  */

/* System Definitions */
#define LED_ACTIVE 5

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
#define MPU_ADDRESS 0x68

/* USB  */
//#define USB_VBUS_PIO PA5_PIO
#define USB_CURRENT_MA 500

/* ADC  */
#define BATTERY_ADC_CHANNEL ADC_CHANNEL_5
#define JOYSTICK_X_ADC_CHANNEL ADC_CHANNEL_2
#define JOYSTICK_Y_ADC_CHANNEL ADC_CHANNEL_3

/* Accelerometer  */
//#define IMU_INT_PIO PA3_PIO
#define ADXL345_ADDRESS 0x53

/* LEDs  */
#define LED_ERROR_PIO PA1_PIO
#define LED_STATUS_PIO PA0_PIO
#define LED_BLUE_PIO PA6_PIO
#define LED_USB_PIO PA5_PIO

/* General  */
// #define APPENDAGE_PIO PA1_PIO
// #define SERVO_PWM_PIO PA2_PIO

/* Button  */
#define MUSIC_BUTTON_PIO PA21_PIO

/* Radio  */
#define RADIO_CS_PIO PA11_PIO
#define RADIO_CE_PIO PA9_PIO
#define RADIO_IRQ_PIO PA15_PIO
#define RADIO_POWER_ENABLE_PIO PA10_PIO

#define RADIO_CH1_PIO PB14_PIO
#define RADIO_CH2_PIO PB13_PIO
#define RADIO_CH3_PIO PB3_PIO
#define RADIO_CH4_PIO PB2_PIO

/* LED tape  */
#define LEDTAPE_PIO PA18_PIO

/* BUZZER  */
#define BUZZER_PIO PA16_PIO



#endif /* TARGET_H  */
