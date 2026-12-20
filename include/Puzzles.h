#pragma once
#include "Math.h"
#include <string>
#include <vector>
#include <functional>

namespace TheWarden {

// ── Base puzzle ───────────────────────────────────────────────────────────────
class PuzzleBase {
public:
    virtual ~PuzzleBase() = default;
    virtual void  init()          = 0;
    virtual void  update(float dt)= 0;
    virtual void  render()        = 0;
    virtual void  onInteract(int touchX, int touchY) = 0;
    virtual bool  isSolved() const{ return m_solved; }
    virtual const std::string& getHint() const { return m_hint; }
    std::function<void()> onSolve;
    void forceSolved() { m_solved = true; }   // restore from a save game

protected:
    bool        m_solved = false;
    std::string m_hint;
    std::string m_name;
};

// ── 1. Key Puzzle ─────────────────────────────────────────────────────────────
class KeyPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
    void onKeyFound(); // call when player picks up hidden key
};

// ── 2. Number Combination ─────────────────────────────────────────────────────
class CombinationPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    std::string m_secret   = "4791";
    std::string m_entered;
    int         m_digitIdx = 0;
};

// ── 3. Electrical Circuit ─────────────────────────────────────────────────────
class CircuitPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    struct Wire { bool connected = false; int fromNode, toNode; };
    std::vector<Wire> m_wires;
    bool circuitComplete() const;
};

// ── 4. Fuse Puzzle ────────────────────────────────────────────────────────────
class FusePuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    bool m_fuseInserted = false;
    bool m_switchFlipped= false;
};

// ── 5. Symbol Puzzle ──────────────────────────────────────────────────────────
class SymbolPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    std::vector<int> m_solution  = {2,0,3,1};
    std::vector<int> m_current   = {0,0,0,0};
    int              m_selected  = -1;
};

// ── 6. Memory Puzzle ──────────────────────────────────────────────────────────
class MemoryPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    static constexpr int GRID = 4; // 4x4 = 16 tiles, 8 pairs
    std::vector<int>  m_tiles;
    std::vector<bool> m_revealed;
    std::vector<bool> m_matched;
    int   m_firstPick  = -1;
    int   m_secondPick = -1;
    float m_flipTimer  = 0.0f;
    int   m_matchCount = 0;
};

// ── 7. Security Panel ─────────────────────────────────────────────────────────
class SecurityPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    std::vector<bool> m_switches;     // 6 switches
    std::vector<bool> m_target;
};

// ── 8. Generator Puzzle ───────────────────────────────────────────────────────
class GeneratorPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    bool m_fuelAdded    = false;
    bool m_cableFixed   = false;
    bool m_started      = false;
    float m_startTimer  = 0.0f;
};

// ── 9. Valve Puzzle ───────────────────────────────────────────────────────────
class ValvePuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    float m_valveAngle   = 0.0f;
    float m_targetAngle  = 270.0f;
    bool  m_valveHandleInserted = false;
};

// ── 10. Classroom Clue Puzzle ─────────────────────────────────────────────────
class ClassroomPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    int  m_cluesFound  = 0;
    int  m_totalClues  = 3;
    bool m_answerEntered = false;
    std::string m_answer = "HELP";
    std::string m_input;
};

// ── 11. Safe Combination ──────────────────────────────────────────────────────
class SafePuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    std::vector<int> m_dials    = {0,0,0};
    std::vector<int> m_combo    = {3,7,2};
    int              m_selDial  = 0;
};

// ── 12. Hidden Passage ────────────────────────────────────────────────────────
class PassagePuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    bool m_leverPulled     = false;
    bool m_symbolsAligned  = false;
};

// ── 13. Communication System ──────────────────────────────────────────────────
class CommPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    bool m_antennaFixed  = false;
    bool m_powerOn       = false;
    bool m_frequencySet  = false;
    float m_freq         = 0.0f;
    float m_targetFreq   = 88.5f;
};

// ── 14. Door Mechanism ────────────────────────────────────────────────────────
class DoorMechPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    std::vector<int> m_gears; // 4 gears, each 0-3 rotation state
    std::vector<int> m_target;
};

// ── 15. Main Gate Mechanism ───────────────────────────────────────────────────
class GateMechPuzzle : public PuzzleBase {
public:
    void init() override;
    void update(float dt) override;
    void render() override;
    void onInteract(int x, int y) override;
private:
    bool  m_keycardInserted   = false;
    bool  m_codeEntered       = false;
    bool  m_leverPulled       = false;
    std::string m_gateCode    = "1987";
    std::string m_inputCode;
};

} // namespace TheWarden
