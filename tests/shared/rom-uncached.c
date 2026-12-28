// Minimal NitroFS types to run the actual uncached adapter against host stdio.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef int BOOL, FSSeekFileMode;
enum { FALSE, TRUE, FS_COMMAND_INVALID, FS_RESULT_SUCCESS, FS_RESULT_FAILURE,
       FS_RESULT_UNSUPPORTED, FS_SEEK_CUR, FS_SEEK_SET, FS_SEEK_END };
enum { FS_ARCHIVE_FLAG_REGISTER = 1, FS_ARCHIVE_FLAG_LOADED = 2, FS_ARCHIVE_FLAG_TABLE_LOAD = 4 };
enum { FS_FILE_STATUS_IS_FILE = 1, FS_FILE_STATUS_IS_DIR = 2 };
typedef struct {
    struct { char ptr[4]; } name;
    u32 fat, fat_bak, fnt, fnt_bak, fat_size, fnt_size, flag;
    void *load_mem;
} FSArchive;
typedef struct { FSArchive *arc; u32 file_id; } FSFileID;
typedef struct { FSArchive *arc; u32 own_id, index, pos; } FSDirPos;
typedef struct {
    char name[128];
    u32 name_len;
    BOOL is_directory;
    FSDirPos dir_id;
    FSFileID file_id;
} FSDirEntry;
typedef struct {
    FILE *pcFilePtr;
    FSArchive *arc;
    int command, stat, error;
    union {
        struct { u32 own_id, top, bottom, pos; } file;
        struct { FSDirPos pos; } dir;
    } prop;
} FSFile;
static u8 headerBuffer[512];
#define HW_ROM_HEADER_BUF headerBuffer
#define HW_CARD_ROM_HEADER headerBuffer
#define HW_CARD_ROM_HEADER_SIZE sizeof headerBuffer
#define NO_ROM_CACHE
#define PSPOKE_FULLDEX
void PSPNativeMemLog(const char *fmt, ...) { (void)fmt; }
#include "../../port/native-audio-app/services/romfs.c"

static unsigned resumes;
int PSPNativeResumedSince(unsigned *seen) {
    if (*seen == resumes)
        return 0;
    *seen = resumes;
    return 1;
}

static void writeRom(const char *bytes) {
    FILE *out = fopen(romPath, "wb");
    assert(out && fwrite(bytes, 1, 8, out) == 8);
    assert(fclose(out) == 0);
}

static void testSharedReopen(void) {
    FSFile first = {0}, second = {0};
    char byte = 0;
    strcpy(romPath, "shared.bin");
    writeRom("abcdefgh");
    romStream = fopen(romPath, "rb");
    assert(romStream);
    ready = TRUE;
    romSize = 8;
    assert(FS_OpenFileDirect(&first, &archive, 0, 4, 1));
    assert(FS_OpenFileDirect(&second, &archive, 4, 8, 2));
    assert(FS_ReadFile(&first, &byte, 1) == 1 && byte == 'a');
    assert(FS_ReadFile(&second, &byte, 1) == 1 && byte == 'e');

    // The old descriptor remains readable. Neither handle may fall back to it.
    assert(rename(romPath, "offline.bin") == 0);
    ++resumes;
    byte = '?';
    assert(FS_ReadFile(&first, &byte, 1) == -1 && !FS_WaitAsync(&first));
    assert(FS_ReadFileAsync(&second, &byte, 1) == -1 && !FS_WaitAsync(&second));
    assert(byte == '?' && first.prop.file.pos == 1 && second.prop.file.pos == 5);

    // Retry through the other handle without another resume event.
    writeRom("ABCDEFGH");
    assert(FS_ReadFileAsync(&second, &byte, 1) == 1 && byte == 'F');
    assert(FS_WaitAsync(&second) && !FS_WaitAsync(&first));
    assert(first.prop.file.pos == 1 && second.prop.file.pos == 6);

    // Changing the path target must have no effect until the next generation.
    assert(rename(romPath, "recovered.bin") == 0);
    writeRom("01234567");
    assert(FS_ReadFile(&first, &byte, 1) == 1 && byte == 'B' && FS_WaitAsync(&first));
    ++resumes;
    assert(FS_ReadFile(&first, &byte, 1) == 1 && byte == '2');
    assert(FS_CloseFile(&first));
    assert(FS_ReadFile(&second, &byte, 1) == 1 && byte == '6');
    assert(second.prop.file.pos == 7 && FS_CloseFile(&second));
    FS_End();
}

int main(void) {
    unsigned us = 1, blocks = 1, seeks = 1;
    FullDexTakeReads(&us, &blocks, &seeks);
    assert(!us && !blocks && !seeks);
    FSFile f = {0}, other = {0};
    char data[4] = "xyz";
    ready = TRUE;
    romSize = 4;
    romStream = fopen("uncached.bin", "wb");
    assert(romStream && fwrite("AB", 1, 2, romStream) == 2);
    assert(FS_OpenFileDirect(&f, &archive, 0, 4, 1));
    assert(FS_OpenFileDirect(&other, &archive, 1, 2, 2));
    assert(f.pcFilePtr != romStream && !FS_OpenFileDirect(&f, &archive, 0, 4, 1));
    // A write-only stream forces a real stdio error. The handle must retain
    // the failure even after the shared stream's error flag is cleared.
    assert(FS_ReadFileAsync(&f, data, 4) == -1 && !FS_WaitAsync(&f));
    assert(f.error == FS_RESULT_FAILURE && !memcmp(data, "xyz", 4));
    assert(!ferror(romStream) && f.prop.file.pos == 0);
    assert(fflush(romStream) == 0);
    resumes++;
    strcpy(romPath, "missing.bin");
    assert(FS_ReadFile(&f, data, 2) == -1 && !FS_WaitAsync(&f));
    strcpy(romPath, "uncached.bin");
    // The physical ROM ends two bytes before the logical file does.
    assert(FS_ReadFileAsync(&f, data, 4) == 2 && !FS_WaitAsync(&f));
    assert(f.prop.file.pos == 2 && !memcmp(data, "ABz", 4));
    assert(feof(romStream) && !ferror(romStream));
    assert(FS_ReadFileAsync(&f, data, 2) == 0 && !FS_WaitAsync(&f));
    assert(f.error == FS_RESULT_FAILURE && f.prop.file.pos == 2 && !memcmp(data, "ABz", 4));

    // A request clipped at the logical boundary succeeds, including when
    // the same physical offset now returns zero bytes at normal EOF.
    assert(FS_SeekFile(&other, INT32_MIN, FS_SEEK_END));
    assert(FS_ReadFile(&other, data, 4) == 1 && data[0] == 'B');
    assert(FS_WaitAsync(&other) && other.prop.file.pos == 2);
    assert(FS_ReadFileAsync(&other, data, 4) == 0 && FS_WaitAsync(&other));
    assert(other.prop.file.pos == 2 && !memcmp(data, "BBz", 4));
    assert(!FS_WaitAsync(&f));
    assert(FS_CloseFile(&other) && !FS_WaitAsync(&other));
    assert(FS_SeekFile(&f, 0, FS_SEEK_SET));
    assert(FS_ReadFileAsync(&f, data, 2) == 2 && FS_WaitAsync(&f));
    assert(FS_SeekFile(&f, INT32_MAX, FS_SEEK_CUR) && f.prop.file.pos == 4);
    assert(FS_ReadFile(&f, data, -1) == -1 && !FS_WaitAsync(&f));
    assert(FS_ReadFileAsync(&f, data, 1) == 0 && FS_WaitAsync(&f));
    assert(f.prop.file.pos == 4 && !memcmp(data, "ABz", 4));
    FS_End();
    assert(FS_ReadFile(&f, data, 2) == -1 && !FS_SeekFile(&f, 0, FS_SEEK_SET));
    testSharedReopen();
}
