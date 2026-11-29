#pragma once
#include <Geode/Geode.hpp>
#include <Geode/binding/LevelManagerDelegate.hpp>

class LevelOpener : public cocos2d::CCObject, public LevelManagerDelegate {

    LevelManagerDelegate* m_prevDelegate = nullptr;
    int m_pendingID = 0;

    void restoreDelegate();
    void openScene(cocos2d::CCScene* scene);

    cocos2d::CCScene* m_queuedScene = nullptr;
    void onTick(float dt);

    public:
        static LevelOpener* get();
        void openLevel(int levelID);
        void loadLevelsFinished(cocos2d::CCArray* levels, char const* key)

    override;
        void loadLevelsFailed(char const* key) override;
        
};