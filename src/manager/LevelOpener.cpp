#include "LevelOpener.hpp"
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>

using namespace geode::prelude;

LevelOpener* LevelOpener::get() {
    static LevelOpener instance;
    return &instance;
}

void LevelOpener::restoreDelegate() {
    if (auto* glm = GameLevelManager::sharedState()) {
        if (glm->m_levelManagerDelegate == this) {
            glm->m_levelManagerDelegate = m_prevDelegate;
        }
    }
    m_prevDelegate = nullptr;
}

void LevelOpener::openScene(cocos2d::CCScene* scene) {
    auto* dir = CCDirector::get();
    if (auto* pl = PlayLayer::get()) {
        m_queuedScene = scene; 
        m_queuedScene->retain();
        pl->onQuit();

        dir->getScheduler()->scheduleSelector(schedule_selector(LevelOpener::onTick), this, 0.05f, false);
        return;
    }

    auto* running = dir->getRunningScene();
    bool onLevelScreen = running && (
        running->getChildByType<LevelInfoLayer>(0) != nullptr ||
        running->getChildByType<LevelBrowserLayer>(0) != nullptr
    );

    auto* fade = CCTransitionFade::create(0.4f, scene);
    if (onLevelScreen) dir->replaceScene(fade);
        else dir->pushScene(fade);
}

void LevelOpener::onTick(float) {
    auto* dir = CCDirector::get();
    if (PlayLayer::get() || typeinfo_cast<CCTransitionScene*>(dir->getRunningScene())) return;
    dir->getScheduler()->unscheduleSelector(schedule_selector(LevelOpener::onTick), this);

    if (m_queuedScene) {
        dir->pushScene(CCTransitionFade::create(0.4f, m_queuedScene));
        m_queuedScene->release();
        m_queuedScene = nullptr;
    }
}

void LevelOpener::openLevel(int levelID) {
    auto* glm = GameLevelManager::sharedState();
    auto* search = GJSearchObject::create(SearchType::Type19, utils::numToString(levelID)); // Search for level and shi

    if (auto* list = glm->getStoredOnlineLevels(search->getKey())) {

        if (list->count() > 0) {
            if (auto* lvl = typeinfo_cast<GJGameLevel*>(list->objectAtIndex(0)))

        {
            openScene(LevelInfoLayer::scene(lvl, false));
            return;

        }
        }
    }

    m_pendingID = levelID;
    m_prevDelegate = glm->m_levelManagerDelegate;
    glm->m_levelManagerDelegate = this;
    glm->getOnlineLevels(search);
}

void LevelOpener::loadLevelsFinished(cocos2d::CCArray* levels, char const*) {
    restoreDelegate();

    if (levels && levels->count() > 0) {
        if (auto* lvl = typeinfo_cast<GJGameLevel*>(levels->objectAtIndex(0))) {
            openScene(LevelInfoLayer::scene(lvl, false));
            return;
        }
    }

    auto* search = GJSearchObject::create(SearchType::Type19, utils::numToString(m_pendingID));
    openScene(LevelBrowserLayer::scene(search));
}

void LevelOpener::loadLevelsFailed(char const*) {
    restoreDelegate();
    Notification::create("Failed to load level!", NotificationIcon::Error)->show();
}