#pragma once

#include "../manager/RouletteManager.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

class RollingLayer;

class RoulettePopup : public geode::Popup {
public:
    static RoulettePopup* create();
    ~RoulettePopup() override;

protected:
    bool init() override;

private:
    cocos2d::CCLabelBMFont* m_modeFilterLabel = nullptr;
    cocos2d::CCLabelBMFont* m_targetLabel = nullptr;
    cocos2d::CCLabelBMFont* m_progressLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;

    cocos2d::CCLayerColor* m_progressFill = nullptr;
    float m_progressBarWidth = 285.0f;

    RollingLayer* m_rollingLayer = nullptr;

    CCMenuItemSpriteExtra* m_goBtn = nullptr;
    CCMenuItemSpriteExtra* m_startBtn = nullptr;
    ButtonSprite* m_startBtnSpr = nullptr;
    CCMenuItemSpriteExtra* m_stopBtn = nullptr;
    CCMenuItemSpriteExtra* m_saveBtn = nullptr;
    CCMenuItemSpriteExtra* m_loadBtn = nullptr;
    CCMenuItemSpriteExtra* m_restartBtn = nullptr;

    int m_listenerToken = 0;
    bool m_isRolling = false;

    void onOpenSettings(cocos2d::CCObject* sender);
    void onOpenHistory(cocos2d::CCObject* sender);
    void onRefreshList(cocos2d::CCObject* sender);
    void onStartOrSpin(cocos2d::CCObject* sender);
    void onGoToLevel(cocos2d::CCObject* sender);
    void triggerAutoNavigate();
    void onStop(cocos2d::CCObject* sender);
    void onSave(cocos2d::CCObject* sender);
    void onLoadSave(cocos2d::CCObject* sender);
    void onRestart(cocos2d::CCObject* sender);

    void showRunSummaryPopup(char const* title);
    void refreshUI();
    void updateActionButtons();
};
