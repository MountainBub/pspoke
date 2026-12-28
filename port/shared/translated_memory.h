// Embedded by the Thumb translators. Keep unaligned loads and stores legal.
// Addresses have already been mapped to the native SDK backing arrays.
extern unsigned char s_HW_LCDC_VRAM[];
extern void PSPNativeVramDirty(const void *, uint32_t);
#define MEM(N,T)                                                            \
    static uint32_t ld##N(uintptr_t p) {                                    \
        T v;                                                                \
        memcpy(&v, (void *)p, sizeof(v));                                   \
        return v;                                                           \
    }                                                                       \
    static void st##N(uintptr_t p, uint32_t v) {                            \
        T w = v;                                                            \
        void *dest = (void *)p;                                             \
        memcpy(dest, &w, sizeof(w));                                        \
    }                                                                       \
    static void vram_st##N(uintptr_t p, uint32_t v) {                       \
        st##N(p, v);                                                        \
        void *dest = (void *)p;                                             \
        if ((uintptr_t)dest - (uintptr_t)s_HW_LCDC_VRAM < 0xA4000u)         \
            PSPNativeVramDirty(dest, sizeof(T));                            \
    }
MEM(8,uint8_t) MEM(16,uint16_t) MEM(32,uint32_t)
#undef MEM
