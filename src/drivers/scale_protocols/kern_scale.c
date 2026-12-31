#include <ctype.h>
#include <math.h>
#include <stdlib.h>

#include "scale_make.h"

/*
    Kern PCB 100-3, version 1 (v1). Other versions of the PCB 100-3 use different serial commands, so this make is
    for v1 alone. Set the scale's data transfer mode to "rE Cr", in which it is asked for each reading ("w",
    stable or not) and tared to zero ("t"), neither with a line ending. 8N1.

    As a scale read in grains sends them, CR LF included:
        stable, 19 bytes:    "       123.06 gn \r\n"
        unstable, 16 bytes:  "       123.04 \r\n"       (no unit)
        negative:            "     - 123.16 gn \r\n"   (a space between the minus and the number)
    The maker's manual (version 1.0, 12/2006) gives 18 and 15 bytes, with a one-letter unit, and a 14-byte "Error"
    line, so the length is not fixed here. The manual's first byte is blank or "M", which is skipped.
*/

// A shorter line is one cut short, or the error line
#define KERN_SCALE_LEAST_BYTES 15

/*
    The scale misses most commands sent while it is asked for readings, so one "t" often does nothing. While a zero
    asked has not landed, the reader is held here, so that no "w" goes: 1 s, then "t", then 2 s. Sent so, "t" took
    at the first try 9 times in 10; sent just after a reply, about once in 8. It gives up after 15 s: a "t" sent long
    after the person asked could zero away powder in the pan.
*/
#define KERN_SCALE_ZERO_WITHIN 0.02f        // gn, one step of the display: read as zeroed
#define KERN_SCALE_ZERO_QUIET_US 1000000u
#define KERN_SCALE_ZERO_SETTLE_US 2000000u
#define KERN_SCALE_ZERO_REPLY_US 500000u    // after the pause, a reading from before it is let pass
#define KERN_SCALE_ZERO_GIVE_UP_US 15000000u

// The scale's, the chip's and FreeRTOS's calls, declared here so that no build file outside this driver changes
extern void scale_write(const char *command, size_t len);
extern uint32_t scale_get_zero_count(void);
extern uint64_t chip_time_us(void);
extern void vTaskDelay(uint32_t ticks);


// The reader's task sleeps, so nothing is asked of the scale meanwhile
static void kern_scale_hold(uint64_t us) {
    uint64_t end_us = chip_time_us() + us;
    while (chip_time_us() < end_us) {
        vTaskDelay(1);
    }
}


// Each reading is looked at; a zero asked is one counted (scale_ask_zero())
static void kern_scale_check_zero(float weight) {
    static uint32_t zero_count = 0;
    static bool waiting = false;
    static uint64_t retry_us = 0;
    static uint64_t give_up_us = 0;

    uint64_t now_us = chip_time_us();
    uint32_t count = scale_get_zero_count();
    if (count != zero_count) {
        zero_count = count;
        waiting = true;
        retry_us = now_us;
        give_up_us = now_us + KERN_SCALE_ZERO_GIVE_UP_US;
    }

    if (!waiting) {
        return;
    }
    if (fabsf(weight) <= KERN_SCALE_ZERO_WITHIN || now_us >= give_up_us) {
        waiting = false;
    }
    else if (now_us >= retry_us) {
        kern_scale_hold(KERN_SCALE_ZERO_QUIET_US);
        scale_write("t", 1);
        kern_scale_hold(KERN_SCALE_ZERO_SETTLE_US);
        retry_us = chip_time_us() + KERN_SCALE_ZERO_REPLY_US;
    }
}


static float kern_scale_parse(const char *frame, size_t len) {
    if (len < KERN_SCALE_LEAST_BYTES || frame[len - 2] != '\r') {
        return NAN;
    }

    const char *at = frame;
    while (*at == ' ' || *at == 'M') {
        at++;
    }

    bool negative = *at == '-';
    if (negative) {
        at++;
        while (*at == ' ') {
            at++;
        }
    }

    if (!isdigit((unsigned char) *at)) {
        return NAN;
    }

    char *end;
    float weight = strtof(at, &end);

    // Only the unit may follow the number
    for (; *end != '\r'; end++) {
        if (*end != ' ' && *end != '%' && !isalpha((unsigned char) *end)) {
            return NAN;
        }
    }

    if (negative) {
        weight = -weight;
    }
    kern_scale_check_zero(weight);
    return weight;
}


const scale_make_t kern_scale_make = {
    .framing = SCALE_FRAME_AT_LF,
    .parse = kern_scale_parse,
    .zero = "t",
    .request = "w",
    .request_ms = 250,
};
