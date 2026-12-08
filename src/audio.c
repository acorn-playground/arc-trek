#include "display.h"

extern const Byte voice_template[], voice_end[];
extern void *claim_rma(int size);
extern void free_rma(void *ptr), remove_voice(int slot);
extern int install_voice(void *ptr), attach_voice(int slot);
static unsigned *voice, *bank;
static int slot, previous;
void sound_open(void) {
    const char *path = "<ArcTrek$Dir>.Sounds";
    int size = file_length(path), code = (int)(voice_end - voice_template), i;
    if (size < 36 || size > 300000)
        return;
    voice = claim_rma(size + code);
    if (!voice)
        return;
    memcpy(voice, voice_template, code);
    bank = (unsigned *)((Byte *)voice + code);
    if (file_load(path, bank) && bank[0] == 36 && bank[8] == (unsigned)size) {
        for (i = 0; i < 8 && bank[i] <= bank[i + 1]; i++) {
        }
        if (i == 8)
            slot = install_voice(voice);
    }
    if (slot) {
        voice[11] = (unsigned)bank;
        previous = attach_voice(slot);
        if (previous >= 0)
            return;
        remove_voice(slot);
        slot = 0;
    }
    free_rma(voice);
    voice = 0;
}
void play_sound(int id) {
    static const int pitch[8] = {166, 165, 102, 201, 84, 65, 36, 22};
    if (voice) {
        voice[10] = (unsigned)&bank[id];
        sound_note(100, 250);
    } else
        sound_note(pitch[id], id == 0 ? 2 : 8);
}
void sound_close(void) {
    if (voice) {
        attach_voice(previous);
        remove_voice(slot);
        free_rma(voice);
        voice = 0;
    }
}
