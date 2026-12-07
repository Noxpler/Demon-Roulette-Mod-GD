#pragma once
#include <Geode/ui/Popup.hpp>
#include <functional>

class SlotPickerPopup : public geode::Popup {
public:
    static SlotPickerPopup* create(bool saveMode, std::function<void()> onDone = nullptr);

protected:
    bool m_saveMode = false;
    std::function<void()> m_onDone;
    cocos2d::CCNode* m_rowsNode = nullptr;
    cocos2d::CCMenu* m_rowsMenu = nullptr;

    bool init(bool saveMode, std::function<void()> onDone);
    void rebuildRows();
};