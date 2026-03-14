//#if defined(__INTELLISENSE__) || defined(__clang__)
//#include ".toolchain/avr_include/avr/io.h"
//#include ".toolchain/avr_include/avr/interrupt.h"
//#else
#include <avr/io.h>
#include <avr/interrupt.h>
//#endif
#include <stdint.h>
#include <stdbool.h>

/*
    ATtiny13A quadrature encoder with debounce for A/B and switch:
    - Inputs (active-low to GND, enable pull-ups):
        A  = PB0 (PCINT0)
        B  = PB1 (PCINT1)
        SW = PB2 (PCINT2)  (debounced)
    - Outputs:
        STEP   = PB5 (pulse on movement) NOTE: PB5 is RESET by default; requires RSTDISBL fuse to use as GPIO
        DIR    = PB3 (1 = CW, 0 = CCW)
        SW_OUT = PB4 (debounced switch level)
    - Timer0: CTC tick for debounce (1 ms)
*/

#define TICK_MS            1U
#define DEBOUNCE_MS        5U          // switch debounce
#define AB_DEBOUNCE_MS     2U           // A/B dwell for stability before decoding
// STEP pulse width (in ms). The old implementation produced a pulse only a few CPU cycles wide.
#define STEP_PULSE_MS      1U
// For 9.6 MHz, prescaler 64 => 1 ms tick: OCR0A = 149
#define OCR0A_TICK         149

// Pins (match PCB wiring)
// Inputs (encoder + switch)
#define PIN_A              PB0
#define PIN_B              PB1
#define PIN_SW             PB2

// Outputs
#define PIN_STEP           PB5
#define PIN_DIR            PB3
#define PIN_SW_OUT         PB4

// === State ===
static volatile uint8_t tick_flag = 0;

// STEP pulse stretcher
static volatile uint8_t step_pulse_remaining_ms = 0;

// Quadrature decode state
static volatile uint8_t ab_curr = 0;     // debounced 2-bit state (A=bit0, B=bit1)
static volatile uint8_t enc_prev = 0;    // previous debounced state
static volatile int8_t  enc_accum = 0;   // accumulate +1/-1 transitions

// A/B debounce
static volatile uint8_t ab_last = 0;     // instant sample last
static volatile uint8_t ab_stable_ms = 0;

// Switch debounce
typedef struct {
    uint8_t stable_level;
    uint8_t last_sample;
    uint8_t stable_time_ms;
} debounce_t;
static volatile debounce_t sw_db;

// === Helpers ===
static inline uint8_t read_ab(void) {
    uint8_t p = PINB;
    return ((p >> PIN_A) & 0x1) | (((p >> PIN_B) & 0x1) << 1); // bit0=A, bit1=B
}
static inline uint8_t read_sw(void) {
    return (PINB & (1 << PIN_SW)) ? 1 : 0;
}
static inline void pulse_step(void) {
    // Stretch pulse so it is measurable/visible.
    PORTB |= (1 << PIN_STEP);
    step_pulse_remaining_ms = (uint8_t)STEP_PULSE_MS;
}

static inline void step_pulse_service(void) {
    if (step_pulse_remaining_ms == 0) return;
    if (step_pulse_remaining_ms > TICK_MS) {
        step_pulse_remaining_ms -= TICK_MS;
        return;
    }
    step_pulse_remaining_ms = 0;
    PORTB &= ~(1 << PIN_STEP);
}

// Valid transition table: +1 CW, -1 CCW, 0 invalid/no change
static inline int8_t quad_delta(uint8_t prev, uint8_t curr) {
    static const int8_t table[4][4] = {
        { 0, +1, -1,  0 },  // prev=00
        { -1, 0,  0, +1 },  // prev=01
        { +1, 0,  0, -1 },  // prev=10
        { 0, -1, +1,  0 }   // prev=11
    };
    return table[prev & 3][curr & 3];
}

// === Interrupts ===
ISR(PCINT0_vect) {
    // Lightweight: just latches the latest instantaneous A/B sample to ab_last
    // This reduces latency between mechanical change and next tick processing.
    ab_last = read_ab();
    // (Switch debouncing stays in timer tick)
}

ISR(TIM0_COMPA_vect) {
    tick_flag = 1;
}

// === Debounce steps (called on tick) ===
static void ab_debounce_step(void) {
    // Compare current instantaneous sample (ab_last) with previous sampled state
    uint8_t s = ab_last; // already read in PCINT; alternatively read_ab() here.
    if (s == ab_curr) {
        // Already stable and published; nothing to do.
        return;
    }

    // Qualify stability over AB_DEBOUNCE_MS
    if (s == enc_prev) {
        // Same as last sampled? accumulate stability
        if (ab_stable_ms < 255) ab_stable_ms += TICK_MS;
    } else {
        // Different sample observed; reset dwell window
        enc_prev = s;
        ab_stable_ms = 0;
    }

    if (ab_stable_ms >= AB_DEBOUNCE_MS) {
        // Publish the new debounced A/B state
        uint8_t prev = ab_curr;
        ab_curr = s;
        ab_stable_ms = 0;

        // Decode transition
        int8_t d = quad_delta(prev, ab_curr);
        if (d != 0) {
            enc_accum += d;

            // Choose step granularity:
            // - threshold 2 => one STEP per half-cycle (2 edges)
            // - threshold 4 => one STEP per full detent (4 edges)
            // - immediate => one STEP per valid edge
            if (enc_accum >= +2) {
                PORTB |= (1 << PIN_DIR); // CW
                pulse_step();
                enc_accum = 0;
            } else if (enc_accum <= -2) {
                PORTB &= ~(1 << PIN_DIR); // CCW
                pulse_step();
                enc_accum = 0;
            }
        }
    }
}

static void debounce_sw_step(void) {
    uint8_t sample = read_sw();
    if (sample == sw_db.last_sample) {
        if (sw_db.stable_time_ms < 255) sw_db.stable_time_ms += TICK_MS;
    } else {
        sw_db.stable_time_ms = 0;
        sw_db.last_sample = sample;
    }
    if (sw_db.stable_time_ms >= DEBOUNCE_MS && sw_db.stable_level != sw_db.last_sample) {
        sw_db.stable_level = sw_db.last_sample;
        if (sw_db.stable_level) PORTB |=  (1 << PIN_SW_OUT);
        else                    PORTB &= ~(1 << PIN_SW_OUT);
    }
}

// === Init ===
static void gpio_init(void) {
    // Inputs
    DDRB &= ~((1 << PIN_A) | (1 << PIN_B) | (1 << PIN_SW));
    PORTB |= (1 << PIN_A) | (1 << PIN_B) | (1 << PIN_SW); // pull-ups

    // Outputs
    DDRB |= (1 << PIN_STEP) | (1 << PIN_DIR) | (1 << PIN_SW_OUT);
    PORTB &= ~((1 << PIN_STEP) | (1 << PIN_DIR) | (1 << PIN_SW_OUT));

    // Pin change interrupts for A/B/SW
    GIMSK |= (1 << PCIE);
    PCMSK |= (1 << PIN_A) | (1 << PIN_B) | (1 << PIN_SW);
}

static void timer0_init(void) {
    TCCR0A = (1 << WGM01);           // CTC
    TCCR0B = (1 << CS01) | (1 << CS00); // prescaler 64
    OCR0A  = (uint8_t)OCR0A_TICK;    // 1 ms tick at 9.6 MHz
    TIMSK0 = (1 << OCIE0A);          // compare A interrupt
}

int main(void) {
    // Initial instantaneous samples
    uint8_t inst = read_ab();
    ab_last = inst;
    enc_prev = inst;      // used for dwell tracking
    ab_curr = inst;       // published debounced state
    ab_stable_ms = 0;
    enc_accum = 0;

    sw_db.stable_level = read_sw();
    sw_db.last_sample = sw_db.stable_level;
    sw_db.stable_time_ms = 0;

    gpio_init();
    timer0_init();
    sei();

    for (;;) {
        if (tick_flag) {
            tick_flag = 0;
            // Update instantaneous A/B in case no PCINT fired (optional fallback)
            ab_last = read_ab();
            ab_debounce_step();
            debounce_sw_step();
            step_pulse_service();
        }
    }
}


