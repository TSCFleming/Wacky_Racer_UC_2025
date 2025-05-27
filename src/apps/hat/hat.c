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
#include "ledtape.h"

#define NUM_LEDS 22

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
uint32_t pwm_freq_hz = 130;
// int song[4] ={130,261,523,220};
#define C1 130
#define D1 146
#define E1 164
#define F1 174
#define G1 196
#define A1 220
#define B1 246
#define C2 261
#define D2 293
#define E2 329
#define F2 349
#define G2 392
#define GS 415
#define A2 440
#define B2 494
#define C3 523
#define D3 587
#define BL 0
// int song[] = {
//     E2, E2, E2, C3, E2, C3, E2, C3, // "E E E C E C E C"
//     G2, E2, C3, G2, E2, G2, A2, B2, // "G E C G E G A B"
//     A2, B2, C3, D3, C3, B2, A2, G2, // "A B C D C B A G"
//     G2, E2, C3, G2, E2, G2, A2, B2  // "G E C G E G A B"
// };
int song[] = {
    D2,D2,D3,BL,A2,BL,BL,GS,BL,G2,BL,F2,F2,D2,F2,G2,C2,C2,D3,BL,A2,BL,BL,GS,BL,G2,BL,F2,F2,D2,F2,G2,B1,B1,D3,BL,A2,BL,BL,GS,BL,G2,BL,F2,F2,D2,F2,G2
};

// typedef struct NoteDict{
//     char* note;
//     int frequency;
// } Note;
// Note notes[] = {
//     {"C1", 130},
//     {"D1", 146},
//     {"E1", 164},
//     {"F1", 174},
//     {"G1", 196},
//     {"A1", 220},
//     {"B1", 246},
//     {"C2", 261},
//     {"D2", 293},
//     {"E2", 329},
//     {"F2", 349},
//     {"G2", 392},
//     {"A2", 440},
//     {"B2", 494},
//     {"C3", 523}
// };

// int get_frequency(const char* note) {
//     int size = sizeof(notes) / sizeof(notes[0]);
//     for (int i = 0; i < size; i++) {
//         if (strcmp(notes[i].note, note) == 0) {
//             return notes[i].frequency;
//         }
//     }
//     return -1; // Return -1 if note is not found
// }
// #define C1 130
// #define D1 146
// #define E1 164
// #define F1 174
// #define G1 196
// #define A1 220
// #define B1 246
// #define C2 261
// #define D2 293
// #define E2 329
// #define F2 349
// #define G2 392
// #define A2 440
// #define B2 494
// #define C3 523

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

int play_music(pwm_t pwm_music)
{
    for (int i = 0; i < (int)(sizeof(song)/sizeof(int)) ; i++)
    {
        // pacer_wait();
        pwm_channels_stop (pwm_channel_mask (pwm_music));
        delay_ms(25);
        pwm_freq_hz = song[i]*2;
        if (pwm_freq_hz != 0){
            pwm_frequency_set (pwm_music, pwm_freq_hz);
            pwm_channels_start (pwm_channel_mask (pwm_music));
        }
        delay_ms(300);
    }
    pwm_channels_stop (pwm_channel_mask (pwm_music));
    return 1;
}

//LED STRIP
uint8_t leds[NUM_LEDS * 3];
int i;
int loop_count = 0;

void update_led_tape (void)
{
    loop_count++;
    for (int i = 0; i < NUM_LEDS; i++)
        {
            if (pwm_freq_hz == 1000){
                leds[i * 3] = 0;
                leds[i * 3 + 1] = 255;
                leds[i * 3 + 2] = 0;
            } else{
                if (loop_count > NUM_LEDS) loop_count = 0;
                int position = (i + loop_count) % NUM_LEDS;  // Use position + loop_count to spread and shift the spectrum
        
                // Mapping the position to RGB values
                if (position < 8) {
                    // Red to Green
                    leds[i * 3 + 1] = 255 - (position * 31);      // Red channel
                    leds[i * 3] = position * 31;          // Green channel
                    leds[i * 3 + 2] = 0;                     // Blue channel
                } else if (position < 16) {
                    // Green to Blue
                    position -= 8;
                    leds[i * 3 + 1] = 0;                         // Red channel
                    leds[i * 3] = 255 - (position * 31);  // Green channel
                    leds[i * 3 + 2] = position * 31;          // Blue channel
                } else {
                    // Blue to Red
                    position -= 16;
                    leds[i * 3 + 1] = position * 42;              // Red channel
                    leds[i * 3] = 0;                     // Green channel
                    leds[i * 3 + 2] = 255 - (position * 42);  // Blue channel
                }

            }
            // Set full green  GRB order
        }
    //Last two lines of LED strip
    pacer_wait();
    ledtape_write (LEDTAPE_PIO, leds, NUM_LEDS * 3);
}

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
        .channel = radio_channel,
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
    pio_output_set (LED_BLUE_PIO, ! LED_ACTIVE);
    pio_config_set (LED_USB_PIO, PIO_OUTPUT_LOW);
    pio_output_set (LED_USB_PIO, !LED_ACTIVE);
    
    pio_config_set (LEDTAPE_PIO, PIO_OUTPUT_LOW);

    pio_config_set (MUSIC_BUTTON_PIO, PIO_PULLUP);
    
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


    
    

    for (i = 0; i < NUM_LEDS; i++)
    {
        // Set full green  GRB order
        leds[i * 3] = 255;
        leds[i * 3 + 1] = 0;
        leds[i * 3 + 2] = 0;
    }
    while (1)
    { 
        // int song_frequency = get_frequency(song[note_count]);
        // pwm_freq_hz = song_frequency;
        
        

        
        // pwm_channels_start (pwm_channel_mask (pwm1));
        // if (pwm_freq_hz <= 523){
        //     pwm_freq_hz = pwm_freq_hz*pow(2, 1/12);
        //     printf("PWM Hz: %ld", pwm_freq_hz);
        //     pwm_frequency_set (pwm1, pwm_freq_hz);
        // } else if (pwm_freq_hz > 523){
        //     pwm_freq_hz = 130;
        //     printf("PWM Hz: %ld", pwm_freq_hz);
        //     pwm_frequency_set (pwm1, pwm_freq_hz);
        // }

        
        
        char buffer[RADIO_PAYLOAD_SIZE + 1];
        char Recbuffer[RADIO_PAYLOAD_SIZE + 1];
        
        uint8_t Recbytes;

        pacer_wait ();

        ticks++;
        if (ticks < PACER_RATE / ACCEL_POLL_RATE){
            nrf24_power_down (nrf);    
            continue;
        }
        ticks = 0;

        if (!pio_input_get (MUSIC_BUTTON_PIO)){
            int music_done = 0;
            while (music_done == 0){
                pacer_wait();
                music_done = play_music (pwm1);
            }
        }
        update_led_tape();

        pio_output_toggle (LED_STATUS_PIO);

        uint16_t data[1];
        adc_read (batt_adc, data, sizeof (data));
        printf (" %d\n", data[0]);

        if (data[0] <= 2700) {
            pio_output_set (LED_BLUE_PIO, LED_ACTIVE);
            //Need to shut down radio enable ONLY FOR KILLING MICRO IN SLEEP MODE
            //pio_output_set(RADIO_POWER_ENABLE_PIO, 0);
            //spi_shutdown(spi_t spi_cfg); DOESN'T WORK
        } else{
            pio_output_set (LED_BLUE_PIO, ! LED_ACTIVE);
            //pio_output_set(RADIO_POWER_ENABLE_PIO, 1);
            //spi_wakeup(spi_t spi_cfg); DOESN'T WORK
        }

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
                float tilt = roll/(M_PI/2) + 0.8*roll; 
                
                float R_Motor = 2*thrust+50*(-tilt)+50*pitch;
                
                float L_Motor = 2*thrust+50*(tilt)+50*pitch;
                // R_Motor -= 50;
                // L_Motor -= 50;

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
                if ((R_Motor > -55) && (R_Motor < 55)){
                    R_Motor = 0;
                }
                if ((L_Motor > -55) && (L_Motor < 55)){
                    L_Motor = 0;
                } 
                // R_Motor *= -1;
                // L_Motor *= -1;
                
                printf ("roll: %5f  pitch: %5f\n", roll, pitch);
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
                            // printf("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n");
                        }
                        // printf ("%ld\n", impact);
                        if (impact != 0){
                            
                            pwm_channels_stop (pwm_channel_mask (pwm1));
                            pwm_freq_hz = 1000;

                            pwm_frequency_set (pwm1, pwm_freq_hz);
                            pwm_channels_start (pwm_channel_mask (pwm1));
                            impact -= 1;
                            if (impact == 0){
                                pwm_channels_stop (pwm_channel_mask (pwm1));
                                pwm_freq_hz = 0;
                            } 
                        } 
                        update_led_tape();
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
