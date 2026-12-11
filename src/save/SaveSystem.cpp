#include "ChapterManager.h"
#include "GameState.h"
#include "Logger.h"
#include <cstdio>
#include <cstring>

namespace TheWarden {

SaveSystem& SaveSystem::get() {
    static SaveSystem inst;
    return inst;
}

bool SaveSystem::hasSave() const {
    FILE* f = fopen(SAVE_FILE, "rb");
    if (f) { fclose(f); return true; }
    return false;
}

bool SaveSystem::save() {
    FILE* f = fopen(SAVE_FILE, "wb");
    if (!f) { LOGE("SaveSystem: cannot open %s for write", SAVE_FILE); return false; }

    auto& gs = GameState::get();

    // Write a simple flat binary blob
    fwrite(&gs.currentChapter,  sizeof(int),   1, f);
    fwrite(&gs.playerHealth,    sizeof(float), 1, f);
    fwrite(&gs.policeCalled,    sizeof(bool),  1, f);
    fwrite(&gs.gateOpen,        sizeof(bool),  1, f);
    fwrite(&gs.checkpointId,    sizeof(int),   1, f);

    unsigned long invBits = gs.inventory.to_ulong();
    fwrite(&invBits, sizeof(unsigned long), 1, f);

    for (int i = 0; i < NUM_STUDENTS; ++i)
        fwrite(&gs.students[i].rescued, sizeof(bool), 1, f);
    for (int i = 0; i < NUM_PUZZLES; ++i) {
        fwrite(&gs.puzzles[i].solved,   sizeof(bool), 1, f);
        fwrite(&gs.puzzles[i].unlocked, sizeof(bool), 1, f);
    }

    fclose(f);
    LOGI("Game saved to %s", SAVE_FILE);
    return true;
}

bool SaveSystem::load() {
    FILE* f = fopen(SAVE_FILE, "rb");
    if (!f) { LOGW("SaveSystem: no save file found"); return false; }

    auto& gs = GameState::get();

    fread(&gs.currentChapter, sizeof(int),   1, f);
    fread(&gs.playerHealth,   sizeof(float), 1, f);
    fread(&gs.policeCalled,   sizeof(bool),  1, f);
    fread(&gs.gateOpen,       sizeof(bool),  1, f);
    fread(&gs.checkpointId,   sizeof(int),   1, f);

    unsigned long invBits = 0;
    fread(&invBits, sizeof(unsigned long), 1, f);
    gs.inventory = std::bitset<32>(invBits);

    for (int i = 0; i < NUM_STUDENTS; ++i)
        fread(&gs.students[i].rescued, sizeof(bool), 1, f);
    for (int i = 0; i < NUM_PUZZLES; ++i) {
        fread(&gs.puzzles[i].solved,   sizeof(bool), 1, f);
        fread(&gs.puzzles[i].unlocked, sizeof(bool), 1, f);
    }

    fclose(f);
    LOGI("Game loaded from %s (chapter %d)", SAVE_FILE, gs.currentChapter);
    return true;
}

void SaveSystem::deleteSave() {
    remove(SAVE_FILE);
    LOGI("Save file deleted");
}

} // namespace TheWarden
