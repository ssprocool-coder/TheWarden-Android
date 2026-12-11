#include "GameState.h"
#include "Logger.h"
#include "AudioManager.h"

namespace TheWarden {

// StudentManager — handles rescuing each of the 10 students.
// Called by puzzle completion callbacks.

static void rescueStudent(int idx) {
    auto& gs = GameState::get();
    if (idx < 0 || idx >= NUM_STUDENTS) return;
    if (gs.students[idx].rescued) return;

    gs.students[idx].rescued = true;
    int total = gs.studentsRescued();
    LOGI("Student rescued: %s (%d/%d)",
         gs.students[idx].name.c_str(), total, NUM_STUDENTS);

    AudioManager::get().playSound(SoundID::SFX_STUDENT_CRY, 0.7f);

    if (total == NUM_STUDENTS) {
        LOGI("All students rescued!");
        AudioManager::get().playSound(SoundID::SFX_REUNION, 1.0f);
    }
}

// Called from PuzzleManager after each cell puzzle is solved
void onCellPuzzleSolved(int cellIndex) {
    rescueStudent(cellIndex);
}

} // namespace TheWarden
