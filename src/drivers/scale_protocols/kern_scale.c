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

    return negative ? -weight : weight;
}


const scale_make_t kern_scale_make = {
    .framing = SCALE_FRAME_AT_LF,
    .parse = kern_scale_parse,
    .zero = "t",
    .request = "w",
    .request_ms = 250,
};
