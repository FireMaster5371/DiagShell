/* Minimal memory helpers: the compiler may emit calls to these even in freestanding mode. */

#include <stddef.h>
#include <stdint.h>

void *memset(void *dst, int value, size_t n) {
    void *ret = dst;
    uint64_t pattern = (uint64_t)(uint8_t)value * 0x0101010101010101ULL;
    size_t q = n >> 3;
    size_t r = n & 7U;

    /* Direction flag is clear on UEFI entry and never set by this code */
    __asm__ volatile("rep stosq" : "+D"(dst), "+c"(q) : "a"(pattern) : "memory");
    __asm__ volatile("rep stosb" : "+D"(dst), "+c"(r) : "a"(pattern) : "memory");
    return ret;
}

void *memcpy(void *dst, const void *src, size_t n) {
    void *ret = dst;
    size_t q = n >> 3;
    size_t r = n & 7U;

    __asm__ volatile("rep movsq" : "+D"(dst), "+S"(src), "+c"(q) : : "memory");
    __asm__ volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(r) : : "memory");
    return ret;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        return memcpy(dst, src, n);   /* forward copy is overlap-safe when dst < src */
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}
