#include "GameState.h"

namespace TheWarden {

GameState& GameState::get() {
    static GameState inst;
    return inst;
}

GameState::GameState() {
    // Init students
    const char* names[] = {
        "Amir","Bella","Carlos","Diana","Ethan",
        "Farah","George","Hannah","Ivan","Younger Brother"
    };
    const char* reactions[] = {
        "Thank you! I thought I'd never get out!",
        "Please hurry — she might come back!",
        "I knew someone would come. Thank you!",
        "She took my phone and everything...",
        "My parents must be so worried.",
        "Is it safe to leave? I'm scared.",
        "I can walk — let's get out of here.",
        "I won't forget what you did for us.",
        "How many of us are still down here?",
        "Brother! I knew you'd come for me!"
    };

    for (int i = 0; i < NUM_STUDENTS; ++i) {
        students[i].name     = names[i];
        students[i].reaction = reactions[i];
    }

    // Init puzzles
    struct PInit { const char* name; const char* hint; };
    PInit pi[NUM_PUZZLES] = {
        {"Cell Key",         "Find the key hidden somewhere in the corridor."},
        {"Number Lock",      "Look for 4 numbers scratched on the walls nearby."},
        {"Electrical Circuit","Connect the wires to restore power to this section."},
        {"Fuse Box",         "Find a spare fuse and insert it into the broken slot."},
        {"Symbol Panel",     "Match the symbols to the ones drawn on the chalkboard."},
        {"Memory Tiles",     "Remember the pattern shown briefly, then reproduce it."},
        {"Security Panel",   "Flip the correct switches — check the blueprint on the wall."},
        {"Generator",        "Find fuel, fix the cable, then start the generator."},
        {"Valve System",     "Attach the valve handle and turn it to the marked position."},
        {"Classroom Clues",  "Search the classroom for 3 hidden clues, then enter the answer."},
        {"Safe",             "Three-digit combination — the numbers are hidden in the office."},
        {"Hidden Passage",   "Pull the lever behind the bookcase and align the wall symbols."},
        {"Radio System",     "Fix the antenna, power it on, and tune to frequency 88.5."},
        {"Door Mechanism",   "Rotate the four gear symbols to match the diagram above the door."},
        {"Main Gate Control","Insert your keycard, enter code 1987, and pull the release lever."}
    };
    for (int i = 0; i < NUM_PUZZLES; ++i) {
        puzzles[i].name = pi[i].name;
        puzzles[i].hint = pi[i].hint;
    }
    puzzles[0].unlocked = true; // First puzzle immediately available
}


void GameState::reset() {
    *this = GameState{};   // private ctor — accessible here (same TU defines it)
}

} // namespace TheWarden
