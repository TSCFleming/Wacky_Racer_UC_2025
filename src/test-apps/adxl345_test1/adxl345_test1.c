/* File:   adxl345_test1.c
   Author: M. P. Hayes, UCECE
   Date:   3 December 2022
   Descr:  Read from an ADXL345 accelerometer and write its output to the USB serial.
*/
#include "pio.h"
#include "delay.h"
#include "target.h"
#include "pacer.h"
#include "usb_serial.h"
#include "adxl345.h"
#include "panic.h"
#include <stdio.h>
#include <math.h>

/*
 * NOTE: you must define ADXL345_ADDRESS in target.h for this to compile.
 */
#ifndef ADXL345_ADDRESS
#error ADXL345_ADDRESS must be defined
#endif

#define PACER_RATE 20
#define ACCEL_POLL_RATE 10

static twi_cfg_t adxl345_twi_cfg =
{
    .channel = TWI_CHANNEL_0,
    .period = TWI_PERIOD_DIVISOR (100000), // 100 kHz
    .slave_addr = 0
};


int
main (void)
{
    twi_t adxl345_twi;
    adxl345_t *adxl345;
    int ticks = 0;
    int count = 0;
    

    // Redirect stdio to USB serial
    usb_serial_stdio_init ();

    pio_config_set (LED_ERROR_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_ERROR_PIO, ! LED_ACTIVE);
    pio_config_set (LED_STATUS_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_STATUS_PIO, ! LED_ACTIVE);
    pio_config_set (LED_BLUE_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_BLUE_PIO, LED_ACTIVE);

    // Initialise the TWI (I2C) bus for the ADXL345
    adxl345_twi = twi_init (&adxl345_twi_cfg);

    if (! adxl345_twi)
        panic (LED_ERROR_PIO, 1);

    // Initialise the ADXL345
    adxl345 = adxl345_init (adxl345_twi, ADXL345_ADDRESS);

    if (! adxl345)
        panic (LED_ERROR_PIO, 2);

    pacer_init (PACER_RATE);

    bool first_loop = false;
    int16_t gravity = 0;

    while (1)
    {
        /* Wait until next clock tick.  */
        pacer_wait ();

        pio_output_toggle (LED_BLUE_PIO);

        ticks++;
        if (ticks < PACER_RATE / ACCEL_POLL_RATE)
            continue;
        ticks = 0;

        pio_output_toggle (LED_STATUS_PIO);

        /* Read in the accelerometer data.  */
        if (! adxl345_is_ready (adxl345))
        {
            count++;
            printf ("Waiting for accelerometer to be ready... %d\n", count);
        }
        else
        {
            int16_t accel[3];
            if (adxl345_accel_read (adxl345, accel))
            {
                if (!first_loop) {
                    gravity = accel[2];
                    first_loop = true;
                }
                printf ("\n\nx: %5d  y: %5d  z: %5d\n", accel[0], accel[1], accel[2]);
                
                //our code
                int16_t total = accel[0]*accel[0] + accel[1]*accel[1] + accel[2]*accel[2];
                if (accel[1] > gravity) {accel[1] = gravity;}
                if (accel[1] < -gravity) {accel[1] = -gravity;}
                float pitch = asin(((float)accel[1])/((float)gravity));
                float roll = atan(((float)accel[0])/((float)accel[2]));

                
                float thrust = 100*(pitch/(M_PI/2));
                float tilt = roll/(M_PI/2); 

                float R_Motor = 1.4*thrust+200*(-tilt)*(-tilt)*(-tilt);
                float L_Motor = 1.4*thrust+200*(tilt)*(tilt)*(tilt);

                if (R_Motor > 100){ //ADD A FLOOR TO THE MOTOR VALUES
                    R_Motor = 100;
                } else if (R_Motor < -100){
                    R_Motor = -100;
                }
                if (L_Motor > 100){
                    L_Motor = 100;
                } else if (L_Motor < -100){
                    L_Motor = -100;
                }




                // float mag = sqrt(pitch*pitch+roll*roll);
                // if (pitch < 0){mag = mag * -1;}
                // float thrust = 100*(mag/(M_PI/2));
                // float tilt = roll/(M_PI/2);
                // float R_Motor = 0.0f;
                // float L_Motor = 0.0f;
                // if (pitch < 0){tilt = tilt * -1;}
                // if (tilt > 0.0f){
                //     R_Motor = thrust;
                //     L_Motor = thrust*-(tilt-1);
                // } else if (tilt < 0.0f){
                //     L_Motor = thrust;
                //     R_Motor = thrust*-(-tilt-1);
                // }


                //, total: %5d, gravity %5d 
                //printf ("roll: %5f  pitch: %5f\n", roll, pitch);
                //printf ("L_Motor: %5f  R_Motor: %5f   thrust: %5f    roll: %5f  pitch: %5f   tilt: %5f\n", L_Motor, R_Motor, thrust, roll, pitch, tilt);
                printf ("\nL_Motor: %6.1f  R_Motor: %6.1f", L_Motor, R_Motor);
                //our code ends
            }
            else
            {
                printf ("ERROR: failed to read acceleration\n");
            }
        }
    }
}
