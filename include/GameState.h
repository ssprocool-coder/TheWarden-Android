#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <string>

namespace TheWarden {

// Inventory item identifiers.  The numeric value is the bit index in
// GameState::inventory (std::bitset<32>) and the index into the name table in
// InventoryUI (src/ui/MainMenu.cpp) -- keep the two in the same order.
//
// NOTE: this block was missing from the uploaded GameState.h (the file was
// truncated, which made the project fail to compile).  It was reconstructed
// from every ItemID / ITEM_COUNT usage in the code base and from the 15-entry
// ITEM_NAMES table in InventoryUI.
enum class ItemID : int {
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
    ITEM_CIRCUIT_WIRE
};
constexpr int ITEM_COUNT = 15;
static_assert(ITEM_COUNT <= 32, "inventory is a std::bitset<32>");

constexpr int NUM_STUDENTS = 10;
constexpr int NUM_PUZZLES = 15;
constexpr int NUM_CHAPTERS = 8;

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
    float    playTime = 0.0f;       // seconds of gameplay (victory screen)
    bool     flashlightOn = true;   // toggled from the inventory
    unsigned pickedMask = 0;      // bit i set = world pickup #i was collected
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
