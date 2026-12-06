#pragma once
#include <Geode/ui/Popup.hpp>
#include <Geode/loader/Event.hpp>
#include "RollingLayer.hpp"


class RoulettePopup : public geode::Popup {
public:
    static RoulettePopup* create();
protected:
    CCMenuItemSpriteExtra* m_startButton = nullptr;
    CCMenuItemSpriteExtra* m_stopButton = nullptr;
    CCMenuItemSpriteExtra* m_saveButton = nullptr;
    CCMenuItemSpriteExtra* m_loadButton = nullptr;
    CCMenuItemSpriteExtra* m_restartButton = nullptr;

    cocos2d::CCLabelBMFont* m_filterLabel = nullptr;
    cocos2d::CCLabelBMFont* m_targetLabel = nullptr;
    cocos2d::CCLabelBMFont* m_progressLabel = nullptr;

    cocos2d::CCLayerColor* m_progressFill = nullptr;
    float m_progressBarWidth = 285.f;

    CCMenuItemSpriteExtra* m_playButton = nullptr;
    geode::ListenerHandle m_settingsListener;

    RollingLayer* m_rollingLayer = nullptr;

    bool init() override;
    void updateButtons();

    void onOpenHistory(cocos2d::CCObject*);
    void onRefreshList(cocos2d::CCObject*);
    void onOpenSettings(cocos2d::CCObject*);
    void onPlay(cocos2d::CCObject*);
    void onOpenSeed(cocos2d::CCObject*);

    void onSpin(cocos2d::CCObject*);
    void onStop(cocos2d::CCObject*);
    void onSave(cocos2d::CCObject*);
    void onLoadSave(cocos2d::CCObject*);
    void onRestart(cocos2d::CCObject*);
    void refreshUI(bool syncWheel = true);
};