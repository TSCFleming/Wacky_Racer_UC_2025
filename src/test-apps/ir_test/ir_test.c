#include "target.h"
#include "usb_serial.h"
#include "pio.h"
#include "irq.h"
#include "cpu.h"
#include "timer.h"
#include "delay.h"
#include <stdio.h>

#define CAPTURE_CHANNEL       2         // TC2
#define CAPTURE_IRQ           AT91C_ID_TC2
#define CAPTURE_EDGE_PIN      AT91C_PA26_TIOA2  // IR input moved here

static volatile uint16_t last_time = 0;
static volatile uint16_t current_time = 0;
static volatile bool edge_detected = false;

// Timer 2 interrupt handler
void tc2_isr(void)
{
    // Read the captured time from RA
    uint16_t new_time = timer_read(CAPTURE_CHANNEL, TIMER_TC_RA);
    last_time = current_time;
    current_time = new_time;
    edge_detected = true;

    // Clear interrupt by reading TC_SR
    volatile uint32_t status = TC1->TC_SR;
    (void)status;
}

void timer_capture_init(void)
{
    // Enable peripheral, configure pin for TIOA2 (PA26)
    timer_enable(CAPTURE_CHANNEL);
    timer_init(CAPTURE_CHANNEL);
    timer_capture_mode_set(CAPTURE_CHANNEL);

    // Prescaler for ~1 μs resolution (48 MHz / 2 = 24 MHz)
    timer_prescaler_set(CAPTURE_CHANNEL, 48000000);

    // Trigger on both edges from TIOA2
    timer_capture_trigger_config(CAPTURE_CHANNEL,
                                 EX_TRG_EACH, EX_TRG_TIOA, RC_COMP_NONE);

    // Load RA on both rising/falling edges
    timer_capture_register_load_config(CAPTURE_CHANNEL,
                                       LDRA_TIOA_EACH, LDRB_TIOA_NONE, LDRB_CLK_NONE);

    // Start timer
    timer_clock_enable(CAPTURE_CHANNEL);
    timer_reset(CAPTURE_CHANNEL);

    // Enable interrupt on RA load
    TC2->TC_IER = AT91C_TC_LDRAS;

    // Set up interrupt vector
    irq_config(CAPTURE_IRQ, 5, tc2_isr);
    irq_enable(CAPTURE_IRQ);
}

int main(void)
{
    usb_serial_stdio_init();
    delay_ms(500);  // Let serial settle
    printf("IR edge capture started on PA26...\n");

    timer_capture_init();

    while (1)
    {
        if (edge_detected)
        {
            edge_detected = false;
            uint16_t dt = current_time - last_time;
            printf("Edge Δt = %u us\n", dt);
        }
    }
}
