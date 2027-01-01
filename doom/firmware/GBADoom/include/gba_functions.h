#ifndef GBA_FUNCTIONS_H
#define GBA_FUNCTIONS_H

#include <string.h>
#include "doomtype.h"
#include "m_fixed.h"

#ifdef GBA
    #include <gba_systemcalls.h>
    #include <gba_dma.h>
#endif


inline static CONSTFUNC int IDiv32 (int a, int b)
{

    //use bios divide on gba.
#ifdef GBA
    return Div(a, b);
#else
    return a / b;
#endif
}

inline static void BlockCopy(void* dest, const void* src, const unsigned int len)
{
#ifdef GBA
    const int words = len >> 2;

    DMA3COPY(src, dest, DMA_DST_INC | DMA_SRC_INC | DMA32 | DMA_IMMEDIATE | words)
#else
    memcpy(dest, src, len & 0xfffffffc);
#endif
}

inline static void CpuBlockCopy(void* dest, const void* src, const unsigned int len)
{
#ifdef GBA
    const unsigned int words = len >> 2;

    CpuFastSet(src, dest, words);
#else
    BlockCopy(dest, src, len);
#endif
}

inline static void BlockSet(void* dest, volatile unsigned int val, const unsigned int len)
{
#ifdef GBA
    const int words = len >> 2;

    DMA3COPY(&val, dest, DMA_SRC_FIXED | DMA_DST_INC | DMA32 | DMA_IMMEDIATE | words)
#else
    /* words: this libc's memset goes byte by byte */
    byte* b = (byte*)dest;
    unsigned int n = len & 0xfffffffc;

    for (; n && ((unsigned int)b & 3); n--)
        *b++ = val;

    unsigned int* d = (unsigned int*)b;
    const unsigned int w = (val & 255) * 0x01010101u;

    for (; n >= 16; n -= 16, d += 4)
        d[0] = w, d[1] = w, d[2] = w, d[3] = w;
    for (b = (byte*)d; n; n--)
        *b++ = val;
#endif
}

inline static void ByteCopy(byte* dest, const byte* src, unsigned int count)
{
    do
    {
        *dest++ = *src++;
    } while(--count);
}

inline static void ByteSet(byte* dest, byte val, unsigned int count)
{
    do
    {
        *dest++ = val;
    } while(--count);
}

inline static void* ByteFind(byte* mem, byte val, unsigned int count)
{
    do
    {
        if(*mem == val)
            return mem;

        mem++;
    } while(--count);

    return NULL;
}

inline static void SaveSRAM(const byte* eeprom, unsigned int size, unsigned int offset)
{
#ifdef GBA
    ByteCopy((byte*)(0xE000000 + offset), eeprom, size);
#endif
}

inline static void LoadSRAM(byte* eeprom, unsigned int size, unsigned int offset)
{
#ifdef GBA
    ByteCopy(eeprom, (byte*)(0xE000000 + offset), size);
#endif
}

//Offset of row y in the frame buffer (SCREENPITCH = 224).
#define ScreenYToOffset(y) (((y) << 8) - ((y) << 5))

#endif // GBA_FUNCTIONS_H
