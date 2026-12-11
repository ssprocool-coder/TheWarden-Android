#include "Puzzles.h"
#include "Player.h"
#include "Logger.h"

namespace TheWarden {

void KeyPuzzle::init() {
    m_name = "Cell Key";
    m_hint = "Search the corridor — a key is hidden somewhere near the pipes.";
    LOGI("KeyPuzzle init");
}

void KeyPuzzle::update(float /*dt*/) {}

void KeyPuzzle::render() {
    // Key is a world prop — no overlay UI needed
}

void KeyPuzzle::onInteract(int /*x*/, int /*y*/) {
    onKeyFound();
}

void KeyPuzzle::onKeyFound() {
    if (m_solved) return;
    m_solved = true;
    LOGI("KeyPuzzle: key found and used");
    if (onSolve) onSolve();
}

} // namespace TheWarden
