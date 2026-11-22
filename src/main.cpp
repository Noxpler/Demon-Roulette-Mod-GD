#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "ui/RoulettePopup.hpp"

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

        if (auto* menu = this->getChildByID("right-button-menu")) {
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