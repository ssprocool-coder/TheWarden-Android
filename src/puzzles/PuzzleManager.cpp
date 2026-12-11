#include "PuzzleManager.h"
#include "GameState.h"
#include "AudioManager.h"
#include "Logger.h"

namespace TheWarden {

PuzzleManager& PuzzleManager::get() {
    static PuzzleManager inst;
    return inst;
}

PuzzleManager::PuzzleManager() {}

void PuzzleManager::init() {
    m_puzzles[0]  = std::make_unique<KeyPuzzle>();
    m_puzzles[1]  = std::make_unique<CombinationPuzzle>();
    m_puzzles[2]  = std::make_unique<CircuitPuzzle>();
    m_puzzles[3]  = std::make_unique<FusePuzzle>();
    m_puzzles[4]  = std::make_unique<SymbolPuzzle>();
    m_puzzles[5]  = std::make_unique<MemoryPuzzle>();
    m_puzzles[6]  = std::make_unique<SecurityPuzzle>();
    m_puzzles[7]  = std::make_unique<GeneratorPuzzle>();
    m_puzzles[8]  = std::make_unique<ValvePuzzle>();
    m_puzzles[9]  = std::make_unique<ClassroomPuzzle>();
    m_puzzles[10] = std::make_unique<SafePuzzle>();
    m_puzzles[11] = std::make_unique<PassagePuzzle>();
    m_puzzles[12] = std::make_unique<CommPuzzle>();
    m_puzzles[13] = std::make_unique<DoorMechPuzzle>();
    m_puzzles[14] = std::make_unique<GateMechPuzzle>();

    for (int i = 0; i < N; ++i) {
        m_puzzles[i]->init();
        int idx = i;
        m_puzzles[i]->onSolve = [idx]() {
            GameState::get().puzzles[idx].solved = true;
            // Unlock next puzzle
            if (idx + 1 < NUM_PUZZLES)
                GameState::get().puzzles[idx+1].unlocked = true;
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_SUCCESS, 1.0f);
            LOGI("Puzzle %d solved!", idx);
        };
    }
    LOGI("PuzzleManager: %d puzzles initialised", N);
}

void PuzzleManager::update(float dt) {
    if (m_activeIdx >= 0 && m_activeIdx < N)
        m_puzzles[m_activeIdx]->update(dt);
}

void PuzzleManager::render() {
    if (m_activeIdx >= 0 && m_activeIdx < N)
        m_puzzles[m_activeIdx]->render();
}

void PuzzleManager::activatePuzzle(int idx) {
    if (idx < 0 || idx >= N) return;
    if (!GameState::get().puzzles[idx].unlocked) {
        LOGW("Puzzle %d not yet unlocked", idx);
        return;
    }
    m_activeIdx = idx;
    LOGI("Puzzle %d activated: %s", idx, GameState::get().puzzles[idx].name.c_str());
}

void PuzzleManager::deactivatePuzzle() {
    m_activeIdx = -1;
}

void PuzzleManager::onInteract(int tx, int ty) {
    if (m_activeIdx >= 0 && m_activeIdx < N)
        m_puzzles[m_activeIdx]->onInteract(tx, ty);
}

PuzzleBase* PuzzleManager::getPuzzle(int idx) {
    if (idx < 0 || idx >= N) return nullptr;
    return m_puzzles[idx].get();
}

bool PuzzleManager::isSolved(int idx) const {
    if (idx < 0 || idx >= N) return false;
    return GameState::get().puzzles[idx].solved;
}

} // namespace TheWarden
