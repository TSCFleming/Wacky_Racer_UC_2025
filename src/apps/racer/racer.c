#include "target.h"
#include "stdio.h"
#include <string.h>
#include "usb_serial.h"
#include "pio.h"
#include "delay.h"
#include "panic.h"
#include "pwm.h"
#include "nrf24.h"
#include "pacer.h"
#include "spi.h"
#include "ledtape.h"
#include "ledbuffer.h"
#include "ir_rc5_rx.h"
#include "adc.h"

#include <stdint.h>
#include "sysclock.h"


#define MOTOR_LEFT_A_PWM_PIO PA25_PIO
#define MOTOR_LEFT_B_PWM_PIO PA24_PIO
#define MOTOR_RIGHT_A_PWM_PIO PA23_PIO
#define MOTOR_RIGHT_B_PWM_PIO PA17_PIO
#define PWM_FREQ_HZ 10e3
#define DELAY_MS 10
#define PACER_RATE 20
#define NUM_LEDS 21

// #define RADIO_CHANNEL 1
// #define RADIO_ADDRESS 0x0123456789LL

#define RADIO_CHANNEL1 1
#define RADIO_CHANNEL2 2
#define RADIO_CHANNEL3 3
#define RADIO_CHANNEL4 4

#define RADIO_CHANNEL 94
#define RADIO_ADDRESS 0x5449841052LL
#define RADIO_PAYLOAD_SIZE 32
//-----------------------------------------------------
#define SHORT_MIN 800
#define SHORT_MAX 1000
#define LONG_MIN  1700
#define LONG_MAX  2000
#define GAP_THRESHOLD 5000  // in microseconds
#define MAX_BITSTRING_LENGTH 64
#define MATCH_LENGTH 20


// Direction codes (21-bit patterns)
const char *UP    =    "01010101001101010101";
const char *DOWN  =    "10101010011010101001";
const char *LEFT  =    "10101010100110101001";
const char *RIGHT =    "01010101010011010101";
const char *MID  =     "10101010101001011001";
const char *ONE  =     "10101010101010101001";
const char *TWO =      "01010101010101010011";
const char *THREE  =   "10101010101010100101";

char * MOTORS_OFF = "+0|+0";
char * MOTORS_FORWARD = "+95|+95";
char * MOTORS_BACKWARD = "-95|-95";
char * MOTORS_RIGHT = "+0|+80";
char * MOTORS_LEFT = "+80|+0";

char bitstring[MAX_BITSTRING_LENGTH + 1];
uint8_t bit_index = 0;



//-----------------------------------------------------
int8_t radio_channel = RADIO_CHANNEL;
static char buf[256];

static pwm_cfg_t pwm_left_a_cfg = {
    .pio = MOTOR_LEFT_A_PWM_PIO,
    .period = PWM_PERIOD_DIVISOR(PWM_FREQ_HZ),
    .duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0),
    .align = PWM_ALIGN_LEFT,
    .polarity = PWM_POLARITY_HIGH,
    .stop_state = PIO_OUTPUT_LOW
};



static pwm_cfg_t pwm_left_b_cfg = {
    .pio = MOTOR_LEFT_B_PWM_PIO,
    .period = PWM_PERIOD_DIVISOR(PWM_FREQ_HZ),
    .duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0),
    .align = PWM_ALIGN_LEFT,
    .polarity = PWM_POLARITY_HIGH,
    .stop_state = PIO_OUTPUT_LOW
};

static pwm_cfg_t pwm_right_a_cfg = {
    .pio = MOTOR_RIGHT_A_PWM_PIO,
    .period = PWM_PERIOD_DIVISOR(PWM_FREQ_HZ),
    .duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0),
    .align = PWM_ALIGN_LEFT,
    .polarity = PWM_POLARITY_HIGH,
    .stop_state = PIO_OUTPUT_LOW
};

static pwm_cfg_t pwm_right_b_cfg = {
    .pio = MOTOR_RIGHT_B_PWM_PIO,
    .period = PWM_PERIOD_DIVISOR(PWM_FREQ_HZ),
    .duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0),
    .align = PWM_ALIGN_LEFT,
    .polarity = PWM_POLARITY_HIGH,
    .stop_state = PIO_OUTPUT_LOW
};

static const adc_cfg_t adc_cfg ={
.bits = 12,
.channels = BIT (ADC_CHANNEL_5),
.trigger = ADC_TRIGGER_SW,
.clock_speed_kHz = 1000
};


pwm_t pwm_left_a;
pwm_t pwm_left_b;
pwm_t pwm_right_a;
pwm_t pwm_right_b;

void update_pwm_forward(int duty_cycle, int motor) {
    switch (motor) {
        case 1:
            // pio_config_set(MOTOR_LEFT_B_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_left_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);

            pwm_left_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);
            // pwm_left_a = pwm_init(&pwm_left_a_cfg);
            if (!pwm_left_a)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_left_a));
            // pwm_start (pwm_left_a);
            break;

        case 2:
            // pio_config_set(MOTOR_RIGHT_B_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_right_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);

            pwm_right_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);
            
            // pwm_right_a = pwm_init(&pwm_right_a_cfg);
            if (!pwm_right_a)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_right_a));
            // pwm_start (pwm_right_a);
            break;
    }
}

void update_pwm_reverse(int duty_cycle, int motor) {
    switch (motor) {
        case 1:
            // pio_config_set(MOTOR_LEFT_A_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_left_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);

            pwm_left_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);
            // pwm_left_b = pwm_init(&pwm_left_b_cfg);
            if (!pwm_left_b)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_left_b));
            // pwm_start (pwm_left_b);
            break;

        case 2:
            // pio_config_set(MOTOR_RIGHT_A_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_right_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);

            pwm_right_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);
            
            // pwm_right_b = pwm_init(&pwm_right_b_cfg);
            if (!pwm_right_b)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_right_b));
            // pwm_start (pwm_right_b);
            break;
    }
}

void pwm(char pwm_string[]) {
    int op1, op2;
    char dir1, dir2;
    //int op1 = pwm_string[1];
    /// +100|+100
    //int op2 = pwm_string[4];
    //char dir1 = pwm_string[0];
    //char dir2 = pwm_string[3];

    sscanf(pwm_string, "%c%d|%c%d",&dir1 ,&op1, &dir2, &op2);
    ///printf("pwm 2: %d\n", op1);
    printf(pwm_string);
    switch (dir1) {
        case '+':
            update_pwm_forward(op1, 1);
            break;
        case '-':
            update_pwm_reverse(op1, 1);
            break;
        default:
            printf("Invalid direction: %c\n", dir1);
    }

    switch (dir2) {
        case '+':
            update_pwm_forward(op2, 2);
            break;
        case '-':
            update_pwm_reverse(op2, 2);
            break;
        default:
            printf("Invalid direction: %c\n", dir2);
    }
    pwm_right_b = pwm_init(&pwm_right_b_cfg);
    pwm_right_b = pwm_init(&pwm_right_b_cfg);
    pwm_left_b = pwm_init(&pwm_left_b_cfg);
    pwm_left_a = pwm_init(&pwm_left_a_cfg);
    pwm_right_a = pwm_init(&pwm_right_a_cfg);
    
    pwm_channels_start(pwm_channel_mask(pwm_left_a) | pwm_channel_mask(pwm_left_b) |
                           pwm_channel_mask(pwm_right_a) | pwm_channel_mask(pwm_right_b));
    pwm_channels_start (pwm_channel_mask (pwm_right_b));
}

void check_direction(void)
{
    bitstring[bit_index] = '\0';  // null-terminate

    const char *tail = bitstring;
    if (bit_index >= MATCH_LENGTH)
        tail = &bitstring[bit_index - MATCH_LENGTH];  // point to last 21 bits

    if (strncmp(tail, UP, MATCH_LENGTH) == 0) {
        printf(" → Direction: UP\n");
        pwm(MOTORS_FORWARD);
    }
    else if (strncmp(tail, DOWN, MATCH_LENGTH) == 0) {
        printf(" → Direction: DOWN\n");
        pwm(MOTORS_BACKWARD);
    }
    else if (strncmp(tail, LEFT, MATCH_LENGTH) == 0) {
        printf(" → Direction: LEFT\n");
        pwm(MOTORS_LEFT);
    }
    else if (strncmp(tail, RIGHT, MATCH_LENGTH) == 0) {
        printf(" → Direction: RIGHT\n");
        pwm(MOTORS_RIGHT);
    }
    else if (strncmp(tail, MID, MATCH_LENGTH) == 0) {
        printf(" → Direction: STOP\n");
        pwm(MOTORS_OFF);
    }
    else if (strncmp(tail, ONE, MATCH_LENGTH) == 0) {
        printf(" → Speed: 1\n");
        MOTORS_FORWARD = "+80|+80";
        MOTORS_BACKWARD = "-80|-80";
        MOTORS_RIGHT = "+0|+75";
        MOTORS_LEFT = "+75|+0";
    }
    else if (strncmp(tail, TWO, MATCH_LENGTH) == 0) {
        printf(" → Speed: 2\n");
        MOTORS_FORWARD = "+90|+90";
        MOTORS_BACKWARD = "-90|-90";
        MOTORS_RIGHT = "+0|+85";
        MOTORS_LEFT = "+85|+0";

    }
    else if (strncmp(tail, THREE, MATCH_LENGTH) == 0) {
        printf(" → Speed: 3\n");
        MOTORS_FORWARD = "+100|+100";
        MOTORS_BACKWARD = "-100|-100";
        MOTORS_RIGHT = "+0|+95";
        MOTORS_LEFT = "+95|+0";

    }
    else {
        printf(" → Unknown command: %s VS UP = %s\n", tail, UP);
        // pwm(MOTORS_OFF);
    }
    // Reset for next sequence
    
    bit_index = 0;
    bitstring[0] = '\0';
}

int main(void) {

    sysclock_init();
    pio_config_set(PA20_PIO, PIO_INPUT);

    printf("IR decoder (last 21-bit pattern matching) on PA20\n");

    uint8_t last_state = pio_input_get(PA20_PIO);
    uint32_t last_time = sysclock_micros();
    
    usb_serial_stdio_init();
    pio_config_set(LED_STATUS_2_PIO, PIO_OUTPUT_HIGH);
    pio_config_set(LED_STATUS_PIO, PIO_OUTPUT_LOW);
    pio_config_set(MOTOR_SLEEP_PIO, PIO_OUTPUT_HIGH);
    pio_config_set(MOTOR_FAULT_PIO, PIO_INPUT);
    pio_config_set(USB_VBUS_PIO, PIO_INPUT);
    pio_config_set(BUMPER_PIO, PIO_INPUT);
    int bumper_hit = 0;
    /// ['+', '0', '|', '+', '0']
    char * motors_off = "+0|+0";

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



    // SPI and NRF24 config
    spi_cfg_t spi_cfg = {
        .channel = 0,
        .clock_speed_kHz = 1000,
        .cs = RADIO_CS_PIO,
        .mode = SPI_MODE_0,
        .cs_mode = SPI_CS_MODE_FRAME,
        .bits = 8
    };

    nrf24_cfg_t nrf24_cfg = {
        .channel = radio_channel,
        .address = RADIO_ADDRESS,
        .payload_size = RADIO_PAYLOAD_SIZE,
        .ce_pio = RADIO_CE_PIO,
        .irq_pio = RADIO_IRQ_PIO,
        .spi = spi_cfg,
    };

    #ifdef RADIO_POWER_ENABLE_PIO
    pio_config_set(RADIO_POWER_ENABLE_PIO, PIO_OUTPUT_HIGH);
    delay_ms(10);
    #endif

    nrf24_t *nrf;
    nrf = nrf24_init(&nrf24_cfg);
    if (!nrf) {
        panic(LED_ERROR_PIO, 2);
    }

    pacer_init(PACER_RATE);
    pio_config_set(LED_ERROR_PIO, PIO_OUTPUT_LOW);
    pio_config_set(LED_STATUS_PIO, PIO_OUTPUT_HIGH);

    pwm_right_b = pwm_init(&pwm_right_b_cfg);
    pwm_left_b = pwm_init(&pwm_left_b_cfg);
    pwm_left_a = pwm_init(&pwm_left_a_cfg);
    pwm_right_a = pwm_init(&pwm_right_a_cfg);

    uint8_t leds_red[NUM_LEDS * 3];
    uint8_t leds_green[NUM_LEDS * 3];
    uint8_t leds_blue[NUM_LEDS * 3];
    uint8_t leds_purple[NUM_LEDS * 3];
    int i;
    for (i = 0; i < NUM_LEDS; i++)
    {
        // Set full green  GRB order
        leds_red[i * 3] = 0;
        leds_red[i * 3 + 1] = 255;
        leds_red[i * 3 + 2] = 0;
        ///
        leds_green[i * 3] = 255;
        leds_green[i * 3 + 1] = 0;
        leds_green[i * 3 + 2] = 0;
        ///
        leds_blue[i * 3] = 0;
        leds_blue[i * 3 + 1] = 0;
        leds_blue[i * 3 + 2] = 255;

        leds_purple[i * 3] = 255;
        leds_purple[i * 3 + 1] = 0;
        leds_purple[i * 3 + 2] = 255;
    }
    ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
    int ir_recieve_mode = 0;
    while (1) 
    {
        char buffer[RADIO_PAYLOAD_SIZE + 1];

        uint8_t bytes = nrf24_read(nrf, buffer, RADIO_PAYLOAD_SIZE);
        
        uint16_t data[1];
        adc_read (batt_adc, data, sizeof (data));
        // printf (" %d\n", data[0]);

        if (data[0] <= 2700) {
            pio_output_low(LED_STATUS_2_PIO);
           
            //Need to shut down radio enable ONLY FOR KILLING MICRO IN SLEEP MODE
            //pio_output_set(RADIO_POWER_ENABLE_PIO, 0);
            //spi_shutdown(spi_t spi_cfg); DOESN'T WORK
        } else {
            pio_output_high(LED_STATUS_2_PIO);\
        }

        // Receives the PWM and sets it to the motors

        if ((bytes != 0) && (ir_recieve_mode == 0)) 
        {
            printf("test\n");
            buffer[bytes] = '\0';
            printf("%s", buffer);
            pio_output_toggle(LED_STATUS_PIO);
            pwm(buffer);
            ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
        }
    
        // Recognizes if the bumper is hit
        if ((pio_input_get(BUMPER_PIO) == 0) && (bumper_hit == 0)) 
        {
            bumper_hit = 1;
            pio_output_low(LED_STATUS_PIO);
            pwm(motors_off);
    
            // While waiting for 5 sec send bumper signal to the other board
            printf("Bumper hit man down.\n");
            int wait = 0;
            nrf24_power_down(nrf);

            while (wait <= 105) 
            {
                ledtape_write (LEDTAPE_PIO, leds_red, NUM_LEDS * 3);
                char buffer[RADIO_PAYLOAD_SIZE + 1];
                pwm(motors_off);
                pacer_wait();
                pio_output_toggle(LED_STATUS_PIO);
                snprintf(buffer, sizeof(buffer), "101");
                if (!nrf24_write(nrf, buffer, RADIO_PAYLOAD_SIZE))
                    pio_output_set(LED_ERROR_PIO, 0);
                else
                    pio_output_set(LED_ERROR_PIO, 1);
                printf("wait: %d\n", wait);
                wait += 1;
            }
            ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);

        } 
        else 
        {
            pio_output_high(LED_STATUS_PIO);
            // printf("N.\n");
        }
    
        if ((pio_input_get(BUMPER_PIO) == 1) && (bumper_hit == 1)) 
        {
            bumper_hit = 0;
            delay_ms(200);
        }
        


        if (pio_input_get(BUTTON_2_PIO) == 0) {
            ir_recieve_mode = 1;
            ledtape_write (LEDTAPE_PIO, leds_blue, NUM_LEDS * 3);
        }
        if (pio_input_get(BUTTON_PIO) == 0) {
            ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
            ir_recieve_mode = 0;
        }

        while (ir_recieve_mode == 1) {
            // pwm(MOTORS_OFF);
            // // Wait for an IR signal
            // int32_t ir_data = ir_rc5_rx_read();
            
            // if (ir_data != IR_RC5_RX_NONE && ir_data != (int)0xFFFFFFFF ) {
            //     ledtape_write (LEDTAPE_PIO, leds_purple, NUM_LEDS * 3);
            //     printf("ir data: %ld\n", ir_data);
            //     // int command = decode_ir_command(ir_data); // You'll need to implement the decoder
            //     // handle_ir_command(command); // Move the motors accordingly
            // }
            // printf("test point 1\n");
            uint8_t state = pio_input_get(PA20_PIO);
            if (state != last_state)
            {
                uint32_t now = sysclock_micros();
                uint32_t dt = now - last_time;
                //printf("test point 2\n");
                if (dt > GAP_THRESHOLD)
                {
                    printf("test point 3\n");
                    
                    if (bit_index > 0)
                        check_direction();
                }
                else if ((dt >= SHORT_MIN && dt <= SHORT_MAX) ||
                        (dt >= LONG_MIN && dt <= LONG_MAX))
                {
                    int count = (dt >= LONG_MIN) ? 2 : 1;
                    uint8_t bit = (last_state == 0 && state == 1) ? 1 :
                                (last_state == 1 && state == 0) ? 0 : 255;

                    if (bit != 255)
                    {
                        for (int i = 0; i < count && bit_index < MAX_BITSTRING_LENGTH; i++)
                            bitstring[bit_index++] = bit + '0';  // store as '0' or '1'
                    }
                }
                // pwm(MOTORS_OFF);
                last_time = now;
                last_state = state;
            }   
            if (pio_input_get(BUTTON_PIO) == 0) {
                ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
                ir_recieve_mode = 0;
            }
            // Recognizes if the bumper is hit
            if ((pio_input_get(BUMPER_PIO) == 0) && (bumper_hit == 0)) 
            {
                bumper_hit = 1;
                pio_output_low(LED_STATUS_PIO);
                pwm(motors_off);
        
                // While waiting for 5 sec send bumper signal to the other board
                printf("Bumper hit man down.\n");
                int wait = 0;
                nrf24_power_down(nrf);

                while (wait <= 105) 
                {
                    ledtape_write (LEDTAPE_PIO, leds_red, NUM_LEDS * 3);
                    char buffer[RADIO_PAYLOAD_SIZE + 1];
                    pwm(motors_off);
                    pacer_wait();
                    pio_output_toggle(LED_STATUS_PIO);
                    snprintf(buffer, sizeof(buffer), "101");
                    if (!nrf24_write(nrf, buffer, RADIO_PAYLOAD_SIZE))
                        pio_output_set(LED_ERROR_PIO, 0);
                    else
                        pio_output_set(LED_ERROR_PIO, 1);
                    printf("wait: %d\n", wait);
                    wait += 1;
                }
                ledtape_write (LEDTAPE_PIO, leds_blue, NUM_LEDS * 3);
            } 
            else 
            {
                pio_output_high(LED_STATUS_PIO);
                // printf("N.\n");
            }
        
            if ((pio_input_get(BUMPER_PIO) == 0) && (bumper_hit == 1)) 
            {
                bumper_hit = 0;
            }
        }
        

    }
      
}

    // while (1) 
    // {
    //     char buffer[RADIO_PAYLOAD_SIZE + 1];

    //     uint8_t bytes = nrf24_read(nrf, buffer, RADIO_PAYLOAD_SIZE);
    
    //     // Receives the PWM and sets it to the motors

    //     if ((bytes != 0) && (ir_recieve_mode == 0)) 
    //     {
    //         printf("test\n");
    //         buffer[bytes] = '\0';
    //         printf("%s", buffer);
    //         pio_output_toggle(LED_STATUS_PIO);
    //         pwm(buffer);
    //         ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
    //     }
    
    //     // Recognizes if the bumper is hit
    //     if ((pio_input_get(BUMPER_PIO) == 0) && (bumper_hit == 0)) 
    //     {
    //         bumper_hit = 1;
    //         pio_output_low(LED_STATUS_PIO);
    //         pwm(motors_off);
    
    //         // While waiting for 5 sec send bumper signal to the other board
    //         printf("Bumper hit man down.\n");
    //         int wait = 0;
    //         nrf24_power_down(nrf);

    //         while (wait <= 105) 
    //         {
    //             ledtape_write (LEDTAPE_PIO, leds_red, NUM_LEDS * 3);
    //             char buffer[RADIO_PAYLOAD_SIZE + 1];
    //             pwm(motors_off);
    //             pacer_wait();
    //             pio_output_toggle(LED_STATUS_PIO);
    //             snprintf(buffer, sizeof(buffer), "101");
    //             if (!nrf24_write(nrf, buffer, RADIO_PAYLOAD_SIZE))
    //                 pio_output_set(LED_ERROR_PIO, 0);
    //             else
    //                 pio_output_set(LED_ERROR_PIO, 1);
    //             printf("wait: %d\n", wait);
    //             wait += 1;
    //         }
    //     } 
    //     else 
    //     {
    //         pio_output_high(LED_STATUS_PIO);
    //         // printf("N.\n");
    //     }
    
    //     if ((pio_input_get(BUMPER_PIO) == 0) && (bumper_hit == 1)) 
    //     {
    //         bumper_hit = 0;
    //     }
        
    //     if (ir_recieve_mode == 1){
    //         ledtape_write (LEDTAPE_PIO, leds_blue, NUM_LEDS * 3);
    //     } 

    //     if (pio_input_get(BUTTON_2_PIO) == 0) {
    //         ir_recieve_mode = 1;
    //         ledtape_write (LEDTAPE_PIO, leds_blue, NUM_LEDS * 3);
    //     }
    //     if (pio_input_get(BUTTON_PIO) == 0) {
    //         ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
    //         ir_recieve_mode = 0;
    //     }

    //     // if (ir_recieve_mode == 1) {
    //     //     // Wait for an IR signal
    //     //     int32_t ir_data = ir_rc5_rx_read();
            
    //     //     if (ir_data != IR_RC5_RX_NONE && ir_data != (int)0xFFFFFFFF ) {
    //     //         printf("ir data: %ld\n", ir_data);
    //     //         int command = decode_ir_command(ir_data); // You'll need to implement the decoder
    //     //         handle_ir_command(command); // Move the motors accordingly
    //     //     }
    // 
// }
