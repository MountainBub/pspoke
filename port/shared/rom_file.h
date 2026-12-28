#pragma once
// NitroFS logical positions are absolute ROM offsets. The adapter owns
// the stream and validates the handle before using these shared rules.
static inline void RomFileInit(FSFile *f, FSArchive *a, u32 top, u32 bottom, u32 index) {
    f->arc = a;
    f->stat = FS_FILE_STATUS_IS_FILE;
    f->error = FS_RESULT_SUCCESS;
    f->prop.file.own_id = index;
    f->prop.file.top = top;
    f->prop.file.bottom = bottom;
    f->prop.file.pos = top;
}

static inline BOOL RomFileSeek(FSFile *f, s32 offset, FSSeekFileMode mode) {
    int64_t pos = offset;
    if (mode == FS_SEEK_SET)
        pos += f->prop.file.top;
    else if (mode == FS_SEEK_CUR)
        pos += f->prop.file.pos;
    else if (mode == FS_SEEK_END)
        pos += f->prop.file.bottom;
    else
        return FALSE;
    if (pos < f->prop.file.top)
        pos = f->prop.file.top;
    if (pos > f->prop.file.bottom)
        pos = f->prop.file.bottom;
    f->prop.file.pos = pos;
    return TRUE;
}

static inline s32 RomReadLength(FSFile *f, void *dst, s32 len) {
    u32 pos = f->prop.file.pos;
    if (!dst || len < 0 || pos < f->prop.file.top || pos > f->prop.file.bottom) {
        f->error = FS_RESULT_FAILURE;
        return -1;
    }
    u32 rest = f->prop.file.bottom - pos;
    return (u32)len > rest ? (s32)rest : len;
}

#ifndef OPT_ROM_CACHE
extern int PSPNativeResumedSince(unsigned *generation);
// Cache-disabled diagnostics still share a single physical stream.
// A failed reopen must leave the resume generation pending for retry.
static s32 RomReadUncached(FSFile *f, void *dst, s32 len, FILE **stream, FILE *(*openStream)(void)) {
    static unsigned seen;
    unsigned next = seen;
    f->error = FS_RESULT_FAILURE;
    if (PSPNativeResumedSince(&next)) {
        FILE *fresh = openStream();
        if (!fresh)
            return -1;
        fclose(*stream);
        *stream = fresh;
        seen = next;
    }
    clearerr(*stream);
    if (fseek(*stream, (long)f->prop.file.pos, SEEK_SET))
        return -1;
    size_t n = fread(dst, 1, (size_t)len, *stream);
    f->prop.file.pos += (u32)n;
    if (ferror(*stream)) {
        clearerr(*stream);
        return -1;
    }
    if (n == (size_t)len)
        f->error = FS_RESULT_SUCCESS;
    return (s32)n;
}
#endif
