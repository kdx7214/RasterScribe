#pragma once
#include <cstdint>
namespace rs {
// Preserve source labels while merging typographic punctuation for recognition.
inline uint32_t normalize_codepoint(uint32_t c) {
    switch(c) {
        case 0x2010: case 0x2011: case 0x2012: case 0x2013:
        case 0x2014: case 0x2015: case 0x2212: return 0x002d;
        case 0x2018: case 0x2019: case 0x201a: case 0x201b:
        case 0x02bc: case 0xff07: return 0x0027;
        default: return c;
    }
}
}
