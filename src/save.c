#include "display.h"

typedef struct {
    unsigned magic, version, generation, hash;
    Game game;
} Record;
static Record record;
static unsigned generation;
static const char *const files[2] = {"<ArcTrek$Dir>.MissionA", "<ArcTrek$Dir>.MissionB"};

static unsigned checksum(void) {
    const Byte *p = (const Byte *)&record.game;
    unsigned h = 2166136261u ^ record.generation, i;
    for (i = 0; i < sizeof(Game); i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
void restore_mission(void) {
    int i;
    for (i = 0; i < 2; i++) {
        if (file_length(files[i]) != (int)sizeof(record) || !file_load(files[i], &record))
            continue;
        if (record.magic != 0x54524341 || record.version != 1 || record.hash != checksum())
            continue;
        if (record.generation > generation) {
            generation = record.generation;
            g = record.game;
        }
    }
}
int save_mission(void) {
    record.magic = 0x54524341;
    record.version = 1;
    record.generation = generation + 1;
    record.game = g;
    record.hash = checksum();
    if (!file_save(files[record.generation & 1], &record, sizeof(record)))
        return 0;
    generation = record.generation;
    return 1;
}
