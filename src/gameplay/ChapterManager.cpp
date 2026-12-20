#include "ChapterManager.h"
#include "GameState.h"
#include "Logger.h"
#include "AudioManager.h"

namespace TheWarden {

ChapterManager& ChapterManager::get() {
    static ChapterManager inst;
    return inst;
}

void ChapterManager::init() {
    LOGI("ChapterManager ready");
}

void ChapterManager::update(float dt) {
    if (m_sequencePlaying) {
        m_chapterTimer += dt;
    }
}

void ChapterManager::triggerChapter(int ch) {
    if (onChapterStart) onChapterStart(ch);
    GameState::get().currentChapter = ch;
    LOGI("Chapter %d triggered", ch);
    switch (ch) {
        case 1: playChapter1_HomeScene();    break;
        case 2: playChapter2_Disappearance();break;
        case 3: playChapter3_Chase();        break;
        case 4: playChapter4_Ambush();       break;
        case 5: playChapter5_WakeInCell();   break;
        case 7: triggerPoliceCall();         break;
        case 8: triggerFinalChase();         break;
        default: break;
    }
}

void ChapterManager::playChapter1_HomeScene() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Listen to your younger brother.");

    std::vector<DialogueLine> lines = {
        {"Younger Brother",
         "Brother... I'm scared. There's an old woman at school...", 5.0f},
        {"Younger Brother",
         "She punishes students who don't finish their work. Brutally.", 5.0f},
        {"Younger Brother",
         "And she's been kidnapping students! Some who told their parents... vanished.", 5.5f},
        {"Younger Brother",
         "Please, you have to help me. I'm terrified.", 4.5f},
        {"Elder Brother",
         "Calm down. Nothing is going to happen to you.", 4.0f},
        {"Elder Brother",
         "Go to your room and sleep. You'll feel better in the morning.", 4.5f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        if (onObjectiveUpdate)
            onObjectiveUpdate("Go to sleep.");
        m_sequencePlaying = false;
        // There is no bed/sleep interaction object in the world yet, so the
        // story would stall here forever; continue straight into Chapter 2.
        triggerChapter(2);
    });
    m_sequencePlaying = true;
}

void ChapterManager::playChapter2_Disappearance() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Investigate the strange sound from your brother's room.");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "...What was that sound?", 3.0f},
        {"Elder Brother",
         "Brother's room is empty! Where is he?!", 3.5f},
        {"Elder Brother",
         "There! Outside the window — an old woman is taking him away!", 4.0f},
        {"Elder Brother",
         "He was telling the truth. I have to save him!", 3.5f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        if (onObjectiveUpdate)
            onObjectiveUpdate("Follow the old woman. Reach the motorcycle.");
        triggerChapter(3);
    });
}

void ChapterManager::playChapter3_Chase() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Follow the old woman to the abandoned school.");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "She's heading towards the old school... I'll follow on the motorcycle.", 4.0f},
        {"Elder Brother",
         "She's entering through the garage. The gate is closing!", 4.0f},
        {"Elder Brother",
         "I have to find another way inside.", 3.5f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        if (onObjectiveUpdate)
            onObjectiveUpdate("Find a way into the abandoned school.");
        triggerChapter(4);
    });
}

void ChapterManager::playChapter4_Ambush() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Explore the abandoned school entrance.");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "This place is massive... and completely dark.", 4.0f},
        {"Elder Brother",
         "Brother must be somewhere inside. I need to move carefully.", 4.0f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        // Ambush event: Granny catches the player
        if (onObjectiveUpdate)
            onObjectiveUpdate("...");
        // Screen flash + faint handled by Engine
        triggerChapter(5);
    });
}

void ChapterManager::playChapter5_WakeInCell() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Escape the cell. Find the other students.");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "Ugh... my head... Where am I?", 3.5f},
        {"Elder Brother",
         "A cell? Wait — the lock is loose. I can get out!", 4.0f},
        {"Elder Brother",
         "There are others down here... I can hear them.", 4.0f},
        {"Elder Brother",
         "I need to rescue all of them and find a way to call the police.", 4.5f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        if (onObjectiveUpdate)
            onObjectiveUpdate("Solve the underground puzzles to rescue students (0/10).");
        GameState::get().currentChapter = 5;
    });
}

void ChapterManager::triggerPoliceCall() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Contact the police using the radio in the Comm Room.");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "Hello? Police? I'm at the old abandoned school on the east road!", 4.5f},
        {"Dispatcher",
         "We read you. Units are on the way. ETA: 10 minutes.", 4.0f},
        {"Elder Brother",
         "I need to open the main gate before they arrive!", 4.0f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        GameState::get().policeCalled = true;
        if (onObjectiveUpdate)
            onObjectiveUpdate("Open the main gate before the police arrive. Avoid Granny!");
        triggerFinalChase();
    });
}

void ChapterManager::triggerFinalChase() {
    if (onObjectiveUpdate)
        onObjectiveUpdate("Reach the main gate mechanism — avoid Granny!");

    std::vector<DialogueLine> lines = {
        {"Elder Brother",
         "She knows someone escaped. I can hear her searching the school!", 4.5f},
        {"Elder Brother",
         "I have to stay hidden and reach the main gate. Almost there!", 4.0f},
    };
    if (onDialogue) onDialogue(lines, nullptr);
}

void ChapterManager::playEnding() {
    std::vector<DialogueLine> lines = {
        {"Police",      "Freeze! Drop the weapon!", 3.5f},
        {"Police",      "Area is secure. We have the suspect.", 4.0f},
        {"Elder Brother","It's okay... we're getting out of here.", 4.0f},
        {"Younger Brother","Brother! I knew you'd come for me!", 4.5f},
        {"Elder Brother","I'm so sorry I didn't believe you. Let's go home.", 5.0f},
    };
    if (onDialogue) onDialogue(lines, [this]() {
        GameState::get().gateOpen = true;
    });
}

} // namespace TheWarden
