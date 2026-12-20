#pragma once
#include "Puzzles.h"
#include "GameState.h"
#include <array>
#include <memory>

namespace TheWarden {

class PuzzleManager {
public:
    static PuzzleManager& get();

    void init();
    void update(float dt);
    void render();

    void activatePuzzle(int idx);      // show puzzle UI
    void deactivatePuzzle();
    bool isActive() const { return m_activeIdx >= 0; }

    void onInteract(int tx, int ty);

    PuzzleBase* getPuzzle(int idx);
    bool        isSolved (int idx) const;
    void        markSolved(int idx) { if (idx >= 0 && idx < N && m_puzzles[idx]) m_puzzles[idx]->forceSolved(); }

private:
    PuzzleManager();
    static constexpr int N = NUM_PUZZLES;
    std::array<std::unique_ptr<PuzzleBase>, N> m_puzzles;
    int m_activeIdx = -1;
};

} // namespace TheWarden
