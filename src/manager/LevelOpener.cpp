#include "LevelOpener.hpp"

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>

using namespace cocos2d;
using namespace geode::prelude;

namespace {

GJGameLevel* findLevel(CCArray* levels, int targetID) {
    if (!levels) return nullptr;
    for (unsigned int i = 0; i < levels->count(); ++i) {
        if (auto* lvl = typeinfo_cast<GJGameLevel*>(levels->objectAtIndex(i))) {
            if (static_cast<int>(lvl->m_levelID.value()) == targetID) {
                return lvl;
            }
        }
    }
    return nullptr;
}

void showScene(CCScene* scene) {
    if (!scene) return;
    auto* dir = CCDirector::get();
    auto* running = dir->getRunningScene();
    bool replacing = running && (
        running->getChildByType<LevelInfoLayer>(0) != nullptr ||
        running->getChildByType<LevelBrowserLayer>(0) != nullptr
    );
    auto* transition = CCTransitionFade::create(0.4f, scene);
    if (replacing) {
        dir->replaceScene(transition);
    } else {
        dir->pushScene(transition);
    }
}

bool isSceneBusy() {
    auto* running = CCDirector::get()->getRunningScene();
    return PlayLayer::get() != nullptr || typeinfo_cast<CCTransitionScene*>(running) != nullptr;
}

}

LevelOpener* LevelOpener::get() {
    static LevelOpener instance;
    return &instance;
}

void LevelOpener::finish(bool ok) {
    if (!m_onDone) return;
    auto cb = std::move(m_onDone);
    m_onDone = nullptr;
    cb(ok);
}

void LevelOpener::clearDelegate() {
    auto* glm = GameLevelManager::sharedState();
    if (glm && glm->m_levelManagerDelegate == this) {
        glm->m_levelManagerDelegate = m_prevDelegate;
    }
    m_prevDelegate = nullptr;
}

void LevelOpener::open(int levelID, std::function<void(bool)> onDone) {
    if (levelID <= 0) {
        if (onDone) onDone(false);
        return;
    }

    m_pendingID = levelID;
    m_onDone = std::move(onDone);

    auto* glm = GameLevelManager::sharedState();
    auto* searchObj = GJSearchObject::create(SearchType::Search, utils::numToString(levelID));
    if (!glm || !searchObj) {
        finish(false);
        return;
    }

    if (auto* stored = glm->getStoredOnlineLevels(searchObj->getKey())) {
        if (auto* match = findLevel(stored, levelID)) {
            Ref<GJGameLevel> lvlRef = match;
            openScene([lvlRef]() {
                return LevelInfoLayer::scene(lvlRef.data(), false);
            });
            return;
        }
    }

    m_pendingKey = searchObj->getKey() ? std::string(searchObj->getKey()) : "";
    if (glm->m_levelManagerDelegate != this) {
        m_prevDelegate = glm->m_levelManagerDelegate;
    }
    glm->m_levelManagerDelegate = this;
    glm->getOnlineLevels(searchObj);
}

void LevelOpener::loadLevelsFinished(CCArray* levels, const char* key) {
    onLevelsLoaded(levels, key);
}

void LevelOpener::loadLevelsFinished(CCArray* levels, const char* key, int) {
    onLevelsLoaded(levels, key);
}

void LevelOpener::loadLevelsFailed(const char* key) {
    onLevelsFailed(key);
}

void LevelOpener::loadLevelsFailed(const char* key, int) {
    onLevelsFailed(key);
}

void LevelOpener::onLevelsLoaded(CCArray* levels, const char* key) {
    if (m_pendingID == 0) return;
    if (!m_pendingKey.empty() && key && m_pendingKey != key) return;

    clearDelegate();
    int targetID = m_pendingID;
    m_pendingID = 0;
    m_pendingKey.clear();

    auto* glm = GameLevelManager::sharedState();
    GJGameLevel* level = findLevel(levels, targetID);
    if (!level && glm) {
        level = glm->getSavedLevel(targetID);
    }

    if (level) {
        Ref<GJGameLevel> lvlRef = level;
        openScene([lvlRef]() {
            return LevelInfoLayer::scene(lvlRef.data(), false);
        });
        return;
    }

    if (auto* searchObj = GJSearchObject::create(SearchType::Search, utils::numToString(targetID))) {
        Ref<GJSearchObject> searchRef = searchObj;
        openScene([searchRef]() {
            return LevelBrowserLayer::scene(searchRef.data());
        });
        return;
    }

    finish(false);
}

void LevelOpener::onLevelsFailed(const char* key) {
    if (m_pendingID == 0) return;
    if (!m_pendingKey.empty() && key && m_pendingKey != key) return;

    clearDelegate();
    int targetID = m_pendingID;
    m_pendingID = 0;
    m_pendingKey.clear();

    if (auto* glm = GameLevelManager::sharedState()) {
        if (auto* saved = glm->getSavedLevel(targetID)) {
            Ref<GJGameLevel> lvlRef = saved;
            openScene([lvlRef]() {
                return LevelInfoLayer::scene(lvlRef.data(), false);
            });
            return;
        }
    }

    Notification::create("Could not download level from GD servers.", NotificationIcon::Error)->show();
    finish(false);
}

void LevelOpener::openScene(std::function<CCScene*()> buildScene) {
    if (auto* pl = PlayLayer::get()) {
        pl->onQuit();
    }

    if (!isSceneBusy()) {
        showScene(buildScene());
        finish(true);
        return;
    }

    auto* sched = CCDirector::get()->getScheduler();
    sched->unscheduleSelector(schedule_selector(LevelOpener::onWaitTick), this);
    m_pendingScene = std::move(buildScene);
    m_waitTicks = 0;
    sched->scheduleSelector(schedule_selector(LevelOpener::onWaitTick), this, 0.05f, false);
    finish(true);
}

void LevelOpener::onWaitTick(float) {
    if (isSceneBusy() && ++m_waitTicks < 60) {
        return;
    }

    CCDirector::get()->getScheduler()->unscheduleSelector(schedule_selector(LevelOpener::onWaitTick), this);
    if (!m_pendingScene) return;

    auto buildScene = std::move(m_pendingScene);
    m_pendingScene = nullptr;
    showScene(buildScene());
}
