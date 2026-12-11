#pragma once

#include <array>
#include <string>
#include <bitset>
#include <cstddef>
#include <cstdint>

namespace TheWarden {

constexpr int NUM_STUDENTS = 10;
constexpr int NUM_PUZZLES = 15;
constexpr int NUM_CHAPTERS = 8;

// Inventory item IDs. Order matches the ITEM_NAMES table in MainMenu.cpp and
// the bit index used in GameState::inventory (std::bitset<32>).
enum ItemID : int {
    ITEM_KEY_CELL_BLOCK = 0,
    ITEM_KEY_STORAGE,
    ITEM_KEY_GARAGE,
    ITEM_KEY_OFFICE,
    ITEM_KEY_COMM,
    ITEM_KEY_MAIN_GATE,
    ITEM_FUSE,
    ITEM_BATTERY,
    ITEM_VALVE_HANDLE,
    ITEM_KEYCARD,
    ITEM_FLASHLIGHT,
    ITEM_NOTE_A,
    ITEM_NOTE_B,
    ITEM_NOTE_C,
    ITEM_CIRCUIT_WIRE,
    ITEM_COUNT
};

struct StudentData {
    bool rescued = false;
    bool visible = false;
    std::string name;
    std::string reaction;
};

struct PuzzleData {
    bool solved = false;
    bool unlocked = false;
    std::string name;
    std::string hint;
};

class GameState {
public:
    int currentChapter = 0;
    bool policeCalled = false;
    bool gateOpen = false;
    bool grannyAlerted = false;

    float playerHealth = 100.0f;
    bool playerHasBrother = false;
    int checkpointId = 0;

    std::bitset<32> inventory;

    std::array<StudentData, NUM_STUDENTS> students;
    std::array<PuzzleData, NUM_PUZZLES> puzzles;

    int studentsRescued() const {
        int n = 0;
        for (const auto& student : students) {
            if (student.rescued) {
                ++n;
            }
        }
        return n;
    }

    int puzzlesSolved() const {
        int n = 0;
        for (const auto& puzzle : puzzles) {
            if (puzzle.solved) {
                ++n;
            }
        }
        return n;
    }

    static GameState& get();

    void reset();

private:
    GameState();
};

} // namespace TheWarden
