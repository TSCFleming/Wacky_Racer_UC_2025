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
#define RADIO_CHANNEL 94
#define RADIO_ADDRESS 0x5449841052LL
#define RADIO_PAYLOAD_SIZE 32

#define IR_RC5_BIT_PERIOD_US 1778

#ifndef IR_RC5_RX_ACTIVE_STATE
/* Most IR demodulators have an active low output.  */
#define IR_RC5_RX_ACTIVE_STATE 0
#endif

#define UP_COMMAND    0x10  // Example command for UP
#define DOWN_COMMAND  0x11  // Example command for DOWN
#define LEFT_COMMAND  0x12  // Example command for LEFT
#define RIGHT_COMMAND 0x13  // Example command for RIGHT

int decode_ir_command(int16_t ir_data) {
    // You should adjust the logic to match the actual encoding of your remote.
    int command = (ir_data >> 6) & 0x3F;  // Extract the 6 command bits

    switch (command) {
        case 0x10:
            return UP_COMMAND;
        case 0x11:
            return DOWN_COMMAND;
        case 0x12:
            return LEFT_COMMAND;
        case 0x13:
            return RIGHT_COMMAND;
        default:
            return -1; // Unknown command
    }
}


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

pwm_t pwm_left_a;
pwm_t pwm_left_b;
pwm_t pwm_right_a;
pwm_t pwm_right_b;

void update_pwm_forward(int duty_cycle, int motor) {
    switch (motor) {
        case 1:
            pio_config_set(MOTOR_LEFT_B_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_left_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);

            pwm_left_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);
            // pwm_left_a = pwm_init(&pwm_left_a_cfg);
            if (!pwm_left_a)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_left_a));
            // pwm_start (pwm_left_a);
            break;

        case 2:
            pio_config_set(MOTOR_RIGHT_B_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_right_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);

            pwm_right_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);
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
            pio_config_set(MOTOR_LEFT_A_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_left_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);

            pwm_left_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);
            // pwm_left_b = pwm_init(&pwm_left_b_cfg);
            if (!pwm_left_b)
                panic(LED_ERROR_PIO, 1);
            // pwm_channels_start(pwm_channel_mask(pwm_left_b));
            // pwm_start (pwm_left_b);
            break;

        case 2:
            pio_config_set(MOTOR_RIGHT_A_PWM_PIO, PIO_OUTPUT_LOW);
            pwm_right_b_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, duty_cycle);

            pwm_right_a_cfg.duty = PWM_DUTY_DIVISOR(PWM_FREQ_HZ, 0);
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
    pwm_left_b = pwm_init(&pwm_left_b_cfg);
    pwm_left_a = pwm_init(&pwm_left_a_cfg);
    pwm_right_a = pwm_init(&pwm_right_a_cfg);
    pwm_channels_start(pwm_channel_mask(pwm_left_a) | pwm_channel_mask(pwm_left_b) |
                           pwm_channel_mask(pwm_right_a) | pwm_channel_mask(pwm_right_b));
}

void handle_ir_command(int command) {
    switch (command) {
        case UP_COMMAND:
            update_pwm_forward(100, 1); // Move Left motor forward
            update_pwm_forward(100, 2); // Move Right motor forward
            break;
        case DOWN_COMMAND:
            update_pwm_reverse(100, 1); // Move Left motor reverse
            update_pwm_reverse(100, 2); // Move Right motor reverse
            break;
        case LEFT_COMMAND:
            update_pwm_reverse(100, 1); // Move Left motor reverse
            update_pwm_forward(100, 2); // Move Right motor forward
            break;
        case RIGHT_COMMAND:
            update_pwm_forward(100, 1); // Move Left motor forward
            update_pwm_reverse(100, 2); // Move Right motor reverse
            break;
        default:
            // Stop all motors
            pwm("+0|+0");
            break;
    }
}

static inline uint8_t ir_rc5_rx_get (void)
{
    return pio_input_get (IR_RC5_RX_PIO) == IR_RC5_RX_ACTIVE_STATE;
}


uint8_t ir_rc5_rx_ready_p (void)
{
    return ir_rc5_rx_get ();
}


static uint16_t ir_rc5_rx_wait_state (uint8_t state)
{
    uint16_t us;
    
    for (us = 0; us < IR_RC5_BIT_PERIOD_US; us++)
    {
        if (ir_rc5_rx_get () == state)
            return us;
        /* TODO: figure out how to determine the fudge term.  Ideally,
           we should poll a counter incremented by the CPU clock.  */
        DELAY_US (1 - 0.4);
    }
    return us;
}


static uint16_t ir_rc5_rx_wait_transition (void)
{
    uint8_t initial;
    
    initial = ir_rc5_rx_get ();

    return ir_rc5_rx_wait_state (!initial);
}


/** Receive RC5 data packet over IR serial link.  
    @return 14-bits of data or error status code
    @note No error checking is performed.  If there is no activity on the
    IR serial link, this function returns immediately.  Otherwise, this
    function blocks until the entire frame is received.  This must be called
    frequently to ensure that a start bit is seen.  */
int16_t ir_rc5_rx_read (void)
{
    int16_t data;
    int i;
    uint16_t us;

    /* Look to see if there is some IR modulation marking the second
       half of the first start bit.  It is possible that we may have
       missed the start bit.  In this case we are likely to
       time out.  */
    if (!ir_rc5_rx_ready_p ())
        return IR_RC5_RX_NONE;

    /* The old RC-5 format had two start bits; this made a bit-bashed
       software implementation easier.  The problem is that we have
       been called just before the falling edge of the start bit.
       So we have to special case these two bits.  */

    /* Search for the next falling transition.  */
    us = ir_rc5_rx_wait_state (0);
    if (us >= IR_RC5_BIT_PERIOD_US)
        return IR_RC5_RX_TIMEOUT;

    if (us > (IR_RC5_BIT_PERIOD_US >> 1))
    {
        /* The field bit is 0.  */
        data = 2;
    }
    else
    {
        /* The field bit is 1; so delay until middle of bit period.  */
        data = 3;
        us = ir_rc5_rx_wait_state (1);
        if (us >= IR_RC5_BIT_PERIOD_US)
            return IR_RC5_RX_TIMEOUT;
    }

    for (i = 2; i < 14; i++)
    {
        data <<= 1;
        
        DELAY_US (0.5 * IR_RC5_BIT_PERIOD_US + 100);

        us = ir_rc5_rx_wait_transition ();
        if (us >= IR_RC5_BIT_PERIOD_US)
            return IR_RC5_RX_TIMEOUT;

        if (ir_rc5_rx_get ())
            data |= 1;
    }

    return data;
}


/** Initialise IR serial receiver driver.  */
void ir_rc5_rx_init (void)
{
    /* Ensure PIO clock activated for reading.  */
    pio_init (IR_RC5_RX_PIO);

    /* Configure IR receiver PIO as input.  */
    pio_config_set (IR_RC5_RX_PIO, PIO_INPUT);
}

int main(void) {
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
        .channel = RADIO_CHANNEL,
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
    }

    int ir_recieve_mode = 0;
    while (1) 
    {
        char buffer[RADIO_PAYLOAD_SIZE + 1];

        uint8_t bytes = nrf24_read(nrf, buffer, RADIO_PAYLOAD_SIZE);
    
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
        


        if (pio_input_get(BUTTON_2_PIO) == 0) {
            ir_recieve_mode = 1;
            ledtape_write (LEDTAPE_PIO, leds_blue, NUM_LEDS * 3);
        }
        if (pio_input_get(BUTTON_PIO) == 0) {
            ledtape_write (LEDTAPE_PIO, leds_green, NUM_LEDS * 3);
            ir_recieve_mode = 0;
        }

        if (ir_recieve_mode == 1) {
            // Wait for an IR signal
            int16_t ir_data = ir_rc5_rx_read();
            if (ir_data != IR_RC5_RX_NONE) {
                int command = decode_ir_command(ir_data); // You'll need to implement the decoder
                handle_ir_command(command); // Move the motors accordingly
                ledtape_write(LEDTAPE_PIO, leds_green, NUM_LEDS * 3); // Visual feedback
            }
        }

    }
      
}
