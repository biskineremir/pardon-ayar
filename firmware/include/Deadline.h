#pragma once
#include <stdint.h>

namespace lamp {
// millis() ile kurulan bitiş zamanı. 0 kapalı demektir. Süre dolunca değer
// sıfırlanır. Sıfırlanmazsa işaretli fark 24,9 gün sonra yeniden pozitif olur
// ve çoktan bitmiş bir süre kendiliğinden yeniden başlar.
inline bool pending(uint32_t& until, uint32_t now) {
    if (until && int32_t(until - now) <= 0) until = 0;
    return until != 0;
}
}  // namespace lamp
