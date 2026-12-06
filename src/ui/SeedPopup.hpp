#pragma once
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <functional>

class SeedPopup : public geode::Popup {
    
    public:
        static SeedPopup* create(std::function<void()> onApply = nullptr);

    protected:
        geode::TextInput* m_input = nullptr;
        std::function<void()> m_onApply;

        bool init(std::function<void()> onApply);
        void onRandom(cocos2d::CCObject*);
        void onCopy(cocos2d::CCObject*);
        void onPaste(cocos2d::CCObject*);
        void onClear(cocos2d::CCObject*);
        void onSave(cocos2d::CCObject*);
};