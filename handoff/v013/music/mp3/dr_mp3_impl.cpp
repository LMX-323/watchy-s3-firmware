// dr_mp3 0.7.5 (pinned upstream dfbebc36e7a17a0f9511798c1bd77d96f0e74413).
// MIT-0 option, full upstream notices in dr_mp3.h. Keep this translation unit
// separate: intentionally no file-path convenience or whole-file decoding.
#define DR_MP3_NO_STDIO
#define DR_MP3_NO_SIMD
#define DR_MP3_ONLY_MP3
#define DRMP3_DATA_CHUNK_SIZE 16384
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
