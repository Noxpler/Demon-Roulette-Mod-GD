#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "ui/RoulettePopup.hpp"
#include "manager/RouletteManager.hpp"

using namespace geode::prelude;

// main screen button
class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto* menubutton = CircleButtonSprite::createWithSpriteFrameName(
            "diffIcon_06_btn_001.png",
            0.9f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Medium
        );

        auto* button = CCMenuItemSpriteExtra::create(
            menubutton,
            this,
            menu_selector(MyMenuLayer::onOpenMenu)
        );
        button->setID("open-menu"_spr);

        if (auto* menu = this->getChildByID("right-side-menu")) {
            menu->addChild(button);
            menu->updateLayout();
         } else {
            auto windowSize = CCDirector::get()->getWinSize();
            auto* fallback = CCMenu::create(); // fallback if you dont got node ids installed (made it not required so yea but recommended to have)
            fallback->setPosition({windowSize.width - 28.f, windowSize.height / 2.f});
            fallback->addChild(button);
            this->addChild(fallback);
        }
        return true;
    }

    void onOpenMenu(CCObject*) {
        RoulettePopup::create()->show();
    }
};

// pause menu button
class $modify(MyPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto* spr = CircleButtonSprite::createWithSpriteFrameName(
            "diffIcon_06_btn_001.png",
            0.9f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Small
        );

        auto* button = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyPauseLayer::onOpenMenu)
        );
        button->setID("pause-menu-button"_spr);

        if (auto* menu = this->getChildByIDRecursive("right-button-menu")) {
            menu->addChild(button);
            menu->updateLayout();
         } else {
            auto windowSize = CCDirector::get()->getWinSize();
            auto* fallback = CCMenu::create(); // fallback if you dont got node ids installed (made it not required so yea but recommended to have)
            fallback->setPosition({windowSize.width - 28.f, windowSize.height / 2.f});
            fallback->addChild(button);
            this->addChild(fallback);
        }
    }

    void onOpenMenu(CCObject*) {
        RoulettePopup::create()->show();
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    void reportCurrent() {
        if (!this->m_level || this->m_isPracticeMode || this->m_isTestMode) return;
        
        int id = this->m_level->m_levelID.value();
        int pct = static_cast<int>(std::clamp(this->getCurrentPercent(), 0.f, 100.f));

        RouletteManager::get()->reportProgress(id, pct);
    }

    void postUpdate(float dt) { PlayLayer::postUpdate(dt); reportCurrent(); }
    void destroyPlayer(PlayerObject* p, GameObject* g) { PlayLayer::destroyPlayer(p, g); reportCurrent(); }
    void onQuit() { reportCurrent(); PlayLayer::onQuit(); }

    void levelComplete() {
        PlayLayer::levelComplete();

        if (!this->m_level || this ->m_isPracticeMode || this->m_isTestMode) return;

        RouletteManager::get()->reportProgress(this->m_level->m_levelID.value(), 100);
    }
};