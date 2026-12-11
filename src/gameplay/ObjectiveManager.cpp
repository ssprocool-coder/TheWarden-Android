#include "ChapterManager.h"
#include "Logger.h"

namespace TheWarden {

ObjectiveManager& ObjectiveManager::get() {
    static ObjectiveManager inst;
    return inst;
}

void ObjectiveManager::setObjective(const std::string& text) {
    m_current = text;
    LOGI("Objective: %s", text.c_str());
    if (onObjectiveChanged) onObjectiveChanged(text);
}

void ObjectiveManager::completeObjective() {
    m_completed = m_current;
    m_current.clear();
    LOGI("Objective complete: %s", m_completed.c_str());
}

} // namespace TheWarden
