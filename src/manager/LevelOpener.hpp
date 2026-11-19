#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/LevelManagerDelegate.hpp>
#include <functional>
#include <string>

class LevelOpener final : public cocos2d::CCObject, public LevelManagerDelegate {
public:
    static LevelOpener* get();

    void open(int levelID, std::function<void(bool)> onDone);

    void loadLevelsFinished(cocos2d::CCArray* levels, const char* key) override;
    void loadLevelsFinished(cocos2d::CCArray* levels, const char* key, int type) override;
    void loadLevelsFailed(const char* key) override;
    void loadLevelsFailed(const char* key, int type) override;
    void setupPageInfo(gd::string info, const char* key) override {}

private:
    LevelOpener() = default;

    int m_pendingID = 0;
    std::string m_pendingKey;
    LevelManagerDelegate* m_prevDelegate = nullptr;
    std::function<void(bool)> m_onDone;
    std::function<cocos2d::CCScene*()> m_pendingScene;
    int m_waitTicks = 0;

    void finish(bool ok);
    void clearDelegate();
    void onLevelsLoaded(cocos2d::CCArray* levels, const char* key);
    void onLevelsFailed(const char* key);
    void openScene(std::function<cocos2d::CCScene*()> buildScene);
    void onWaitTick(float dt);
};
