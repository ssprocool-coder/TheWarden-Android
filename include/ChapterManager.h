#pragma once
#include "GameState.h"
#include "UI.h"
#include <functional>
#include <string>

namespace TheWarden {

class ChapterManager {
public:
    static ChapterManager& get();

    void init();
    void update(float dt);

    void triggerChapter(int chapterNum);
    int  getCurrentChapter() const { return GameState::get().currentChapter; }

    // Story sequences
    void playChapter1_HomeScene();
    void playChapter2_Disappearance();
    void playChapter3_Chase();
    void playChapter4_Ambush();
    void playChapter5_WakeInCell();
    void triggerPoliceCall();
    void triggerFinalChase();
    void playEnding();

    std::function<void(const std::string&)> onObjectiveUpdate;
    std::function<void(int)>                onChapterStart;   // engine hook (spawn points etc.)
    std::function<void(const std::vector<DialogueLine>&, std::function<void()>)> onDialogue;

private:
    ChapterManager() = default;
    float m_chapterTimer = 0.0f;
    bool  m_sequencePlaying = false;
};

// ── Objective Manager ─────────────────────────────────────────────────────────
class ObjectiveManager {
public:
    static ObjectiveManager& get();

    void  setObjective(const std::string& text);
    const std::string& getObjective() const { return m_current; }
    void  completeObjective();

    std::function<void(const std::string&)> onObjectiveChanged;

private:
    std::string m_current;
    std::string m_completed;
};

// ── Save System ───────────────────────────────────────────────────────────────
class SaveSystem {
public:
    static SaveSystem& get();

    bool save();
    bool load();
    bool hasSave() const;
    void deleteSave();
    // App-private files dir from Context.getFilesDir() (multi-user safe).
    void setDirectory(const std::string& dir) { m_path = dir + "/save.dat"; }

private:
    SaveSystem() = default;
    std::string m_path = "/data/data/com.thewarden/files/save.dat";
};

} // namespace TheWarden
