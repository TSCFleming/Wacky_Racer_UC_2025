#include "target.h"
#include "usb_serial.h"
#include "pio.h"
#include "sysclock.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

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

char bitstring[MAX_BITSTRING_LENGTH + 1];
uint8_t bit_index = 0;

void check_direction(void)
{
    bitstring[bit_index] = '\0';  // null-terminate

    const char *tail = bitstring;
    if (bit_index >= MATCH_LENGTH)
        tail = &bitstring[bit_index - MATCH_LENGTH];  // point to last 21 bits

    if (strncmp(tail, UP, MATCH_LENGTH) == 0)
        printf(" → Direction: UP\n");
    else if (strncmp(tail, DOWN, MATCH_LENGTH) == 0)
        printf(" → Direction: DOWN\n");
    else if (strncmp(tail, LEFT, MATCH_LENGTH) == 0)
        printf(" → Direction: LEFT\n");
    else if (strncmp(tail, RIGHT, MATCH_LENGTH) == 0)
        printf(" → Direction: RIGHT\n");
    else
        printf(" → Unknown command: %s VS UP = %s\n", tail, UP);

    // Reset for next sequence
    bit_index = 0;
    bitstring[0] = '\0';
}

int main(void)
{
    usb_serial_stdio_init();
    sysclock_init();
    pio_config_set(PA20_PIO, PIO_INPUT);

    printf("IR decoder (last 21-bit pattern matching) on PA20\n");

    uint8_t last_state = pio_input_get(PA20_PIO);
    uint32_t last_time = sysclock_micros();

    while (1)
    {
        uint8_t state = pio_input_get(PA20_PIO);
        if (state != last_state)
        {
            uint32_t now = sysclock_micros();
            uint32_t dt = now - last_time;

            if (dt > GAP_THRESHOLD)
            {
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

            last_time = now;
            last_state = state;
        }
    }
}
