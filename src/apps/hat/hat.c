/* File:   
   Author: 
   Date:   
   Descr:  
*/
#include "pwm.h"
#include "nrf24.h"
#include "pio.h"
#include "delay.h"
#include "target.h"
#include "pacer.h"
#include "usb_serial.h"
#include "spi.h"
#include "adxl345.h"
#include "panic.h"
#include "stdio.h"
#include "stdlib.h"
#include "mcu.h"
#include "delay.h"
#include "adc.h"
#include <math.h>
#include <string.h>


#ifndef ADXL345_ADDRESS
#error ADXL345_ADDRESS must be defined
#endif

#define PACER_RATE 20
#define ACCEL_POLL_RATE 10

#define RADIO_CHANNEL1 1
#define RADIO_CHANNEL2 2
#define RADIO_CHANNEL3 3
#define RADIO_CHANNEL4 4
#define RADIO_CHANNEL 94
#define RADIO_ADDRESS 0x5449841052LL
#define RADIO_PAYLOAD_SIZE 32

#define PWM1_PIO PA16_PIO //Buzzer
#define PWM2_PIO PA25_PIO

// If you are using PWM to drive a motor you will need
// to choose a lower frequency!
#define PWM_FREQ_HZ 50
//int pwm_freq_hz = 50;

static const pwm_cfg_t pwm1_cfg =
{
    .pio = PWM1_PIO,
    .period = PWM_PERIOD_DIVISOR (PWM_FREQ_HZ),
    .duty = PWM_DUTY_DIVISOR (PWM_FREQ_HZ, 50),
    .align = PWM_ALIGN_LEFT,
    .polarity = PWM_POLARITY_LOW,
    .stop_state = PIO_OUTPUT_LOW
};

static twi_cfg_t adxl345_twi_cfg =
{
    .channel = TWI_CHANNEL_0,
    .period = TWI_PERIOD_DIVISOR (100000), // 100 kHz
    .slave_addr = 0
};

static const adc_cfg_t adc_cfg =
{
    .bits = 12,
    .channels = BIT (ADC_CHANNEL_0),
    .trigger = ADC_TRIGGER_SW,
    .clock_speed_kHz = 1000
};

int32_t impact = 0;
int8_t radio_channel = RADIO_CHANNEL;

int
main (void)
{
    pio_config_set (RADIO_CH1_PIO, PIO_PULLUP);
    pio_config_set (RADIO_CH2_PIO, PIO_PULLUP);
    pio_config_set (RADIO_CH3_PIO, PIO_PULLUP);
    pio_config_set (RADIO_CH4_PIO, PIO_PULLUP);
    if (!pio_input_get (RADIO_CH1_PIO)){
        radio_channel = RADIO_CHANNEL1;
    } else if (!pio_input_get (RADIO_CH2_PIO)){
        radio_channel = RADIO_CHANNEL2;
    } else if (!pio_input_get (RADIO_CH3_PIO)){
        radio_channel = RADIO_CHANNEL3;
    } else if (!pio_input_get (RADIO_CH4_PIO)){
        radio_channel = RADIO_CHANNEL4;
        impact = 1;
    } 

    adc_t batt_adc;
    batt_adc = adc_init (&adc_cfg);
    batt_adc->channels = BIT(BATTERY_ADC_CHANNEL);

    spi_cfg_t spi_cfg =
    {
        .channel = 0,
        .clock_speed_kHz = 1000,
        .cs = RADIO_CS_PIO,
        .mode = SPI_MODE_0,
        .cs_mode = SPI_CS_MODE_FRAME,
        .bits = 8
    };
    nrf24_cfg_t nrf24_cfg =
    {
        .channel = RADIO_CHANNEL,
        .address = RADIO_ADDRESS,
        .payload_size = RADIO_PAYLOAD_SIZE,
        .ce_pio = RADIO_CE_PIO,
        .irq_pio = RADIO_IRQ_PIO,
        .spi = spi_cfg,
    };
    
    twi_t adxl345_twi;
    adxl345_t *adxl345;
    nrf24_t *nrf;
    int ticks = 0;
    int count = 0;
    

    // Redirect stdio to USB serial
    usb_serial_stdio_init ();

    pio_config_set (LED_ERROR_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_ERROR_PIO, LED_ACTIVE);
    pio_config_set (LED_STATUS_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_STATUS_PIO, ! LED_ACTIVE);
    pio_config_set (LED_BLUE_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_BLUE_PIO, LED_ACTIVE);
    pio_config_set (LED_USB_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_USB_PIO, !LED_ACTIVE);
    
    pwm_t pwm1;

    pwm1 = pwm_init (&pwm1_cfg);
    if (! pwm1)
        panic (LED_ERROR_PIO, 1);

    pio_config_set (RADIO_POWER_ENABLE_PIO, PIO_OUTPUT_HIGH);
    //pio_output_set(RADIO_POWER_ENABLE_PIO, 1);
    delay_ms (10);

    // Initialise the TWI (I2C) bus for the ADXL345
    adxl345_twi = twi_init (&adxl345_twi_cfg);

    if (! adxl345_twi)
        panic (LED_ERROR_PIO, 1);

    // Initialise the ADXL345
    adxl345 = adxl345_init (adxl345_twi, ADXL345_ADDRESS);

    if (! adxl345)
        panic (LED_ERROR_PIO, 2);

    pacer_init (PACER_RATE);


    nrf = nrf24_init (&nrf24_cfg);
    if (! nrf)
        panic (LED_ERROR_PIO, 2);

    bool first_loop = false;
    int16_t gravity = 0;


    while (1)
    { 
        char buffer[RADIO_PAYLOAD_SIZE + 1];
        char Recbuffer[RADIO_PAYLOAD_SIZE + 1];

        
        uint8_t Recbytes;

        // if (!nrf24_listen (nrf)){
        //     panic (LED_ERROR_PIO, 6);
        //     printf("Radio receive Error\n");
        // } else{
        // printf("radio channel    %d\n", radio_channel);
        // delay_ms (100);
        // printf("bbbbbbbbbbbbbbbbbBBBBBBBB\n");
        
        // }
        /* Wait until next clock tick.  */
        pacer_wait ();

        

        ticks++;
        if (ticks < PACER_RATE / ACCEL_POLL_RATE){
            nrf24_power_down (nrf);    
            continue;
        }
        ticks = 0;

        pio_output_toggle (LED_STATUS_PIO);

        uint16_t data[1];
        adc_read (batt_adc, data, sizeof (data));
        printf (" %d\n", data[0]);

        if (data[0] <= 2900) {
            pio_output_toggle (LED_ERROR_PIO);
            //Need to shut down radio enable
            //pio_output_set(RADIO_POWER_ENABLE_PIO, 0);
            //spi_shutdown(spi_t spi_cfg); DOESN"T WORK
        } //else{
            //pio_output_set(RADIO_POWER_ENABLE_PIO, 1);
            //spi_wakeup(spi_t spi_cfg); DOESN'T WORK
        //}

        
        
        // uint8_t bytes;
        // bytes = nrf24_read (nrf, buffer, RADIO_PAYLOAD_SIZE);
        // if (bytes != 0)
        // {
        //     buffer[bytes] = 0;
        //     printf ("%s\n", buffer);
        //     pio_output_toggle (LED_STATUS_PIO);
        // }
        
        
        
        // nrf24_power_down (nrf);
        // /* Read in the accelerometer data.  */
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
                
                int16_t total = accel[0]*accel[0] + accel[1]*accel[1] + accel[2]*accel[2];
                if (accel[1] > gravity) {accel[1] = gravity;}
                if (accel[1] < -gravity) {accel[1] = -gravity;}
                float pitch = asin(((float)accel[1])/((float)gravity));
                float roll = atan(((float)accel[0])/((float)accel[2]));

                
                float thrust = 100*(pitch/(M_PI/2));
                float tilt = roll/(M_PI/2); 

                float R_Motor = 1.4*thrust+200*(-tilt)*(-tilt)*(-tilt);
                float L_Motor = 1.4*thrust+200*(tilt)*(tilt)*(tilt);

                if (R_Motor > 100){
                    R_Motor = 100;
                } else if (R_Motor < -100){
                    R_Motor = -100;
                }
                if (L_Motor > 100){
                    L_Motor = 100;
                } else if (L_Motor < -100){
                    L_Motor = -100;
                }
                if ((R_Motor > -5) && (R_Motor < 5)){
                    R_Motor = 0;
                }
                if ((L_Motor > -5) && (L_Motor < 5)){
                    L_Motor = 0;
                } 

                //printf ("roll: %5f  pitch: %5f\n", roll, pitch);
                //printf ("L_Motor: %5f  R_Motor: %5f   thrust: %5f    roll: %5f  pitch: %5f   tilt: %5f\n", L_Motor, R_Motor, thrust, roll, pitch, tilt);
                printf("radio channel    %d\n", radio_channel);
                printf ("\nL_Motor: %6.1f  R_Motor: %6.1f", L_Motor, R_Motor);
                char op1 = '+';
                char op2 = '+';
                if (L_Motor < 0) op1 = '-';
                if (R_Motor < 0) op2 = '-';

                snprintf (buffer, sizeof (buffer), "%c%d|%c%d\r\n", op1, abs((int)L_Motor), op2, abs((int)R_Motor));

                if (! nrf24_write (nrf, buffer, RADIO_PAYLOAD_SIZE)){
                    pio_output_set (LED_ERROR_PIO, 1);
                    printf("Radio Send Error\n");
                    nrf24_power_down(nrf);
                    
                    // impact = 1;
                    int32_t flag = 10;
                    while((impact > 0) || (flag > 0)){
                        pacer_wait();
                        if (nrf24_read (nrf, Recbuffer, RADIO_PAYLOAD_SIZE)){
                            //delay_ms (100);
                            //Recbuffer[Recbytes] = 0;
                            printf ("%s   %d\n", Recbuffer, sizeof(Recbuffer));
                            int out1;
                            sscanf(Recbuffer, "%d", &out1);
                            if (out1 == 101){
                                impact = 10;
                            }
                            printf("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n");
                        }

                        printf ("%ld\n", impact);
                        //uint32_t pwm_freq_hz = 1000;
                        if (impact != 0){
                            //pwm_freq_hz = 50;
                            //pwm_frequency_set (pwm1, pwm_freq_hz);
                            pwm_channels_start (pwm_channel_mask (pwm1));
                            impact -= 1;
                            if (impact == 0){
                                pwm_channels_stop (pwm_channel_mask (pwm1));
                            } 
                        } 
                        // else {
                            //pwm_freq_hz++;
                            //pwm_frequency_set (pwm1, pwm_freq_hz);
                            //if (pwm_freq_hz > 3000){
                                //pwm_freq_hz = 1000;
                                //pwm_frequency_set (pwm1, pwm_freq_hz);
                            //}
                            
                        // }
                        if (flag > 0) flag--;
                    }

                } else {
                    pio_output_set (LED_ERROR_PIO, 0);
                }
                
            }
            else
            {
                printf ("ERROR: failed to read acceleration\n");
            }
        }
        
    }
}
