#include <math.h>
#include <stdlib.h>

#include "scale_make.h"

/*
    Kern PCB 100-3, version 1 (v1): asked for each reading ("w"), and tared to zero ("t"). Neither command takes
    a line ending. Other versions of the PCB 100-3 use different serial commands, so this make is for v1 alone.
    A reading is 18 bytes, its CR LF included, with a minus in the second byte of the header.
*/
typedef union {
    struct __attribute__((__packed__)){
        char header[2];
        char data[10];
        char unit[4];
        char terminator[2];
    };
    char bytes[18];
} kern_scale_data_format_t;


static float kern_scale_parse(const char *frame, size_t len) {
    (void) len;
    const kern_scale_data_format_t *msg = (const kern_scale_data_format_t *) frame;

    char *endptr;
    float weight = strtof(msg->data, &endptr);

    if (endptr == msg->data) {
        // Conversion failed
        return NAN;
    }

    return msg->header[1] == '-' ? -weight : weight;
}


const scale_make_t kern_scale_make = {
    .framing = SCALE_FRAME_AT_LF,
    .length = sizeof(kern_scale_data_format_t),
    .parse = kern_scale_parse,
    .zero = "t",
    .request = "w",
    .request_ms = 250,
};
