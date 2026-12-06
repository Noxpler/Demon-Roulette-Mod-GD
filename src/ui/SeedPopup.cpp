#include "SeedPopup.hpp"
#include "../manager/RouletteManager.hpp"
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/ui/Layout.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/general.hpp>
#include <Geode/utils/random.hpp>
#include <Geode/utils/string.hpp>

using namespace geode::prelude;

SeedPopup* SeedPopup::create(std::function<void()> onApply) {
    auto* ret = new SeedPopup();

    if (ret && ret->init(std::move(onApply))) {
        ret->autorelease();
        return ret;
    }
    delete ret;

    return nullptr;
}

bool SeedPopup::init(std::function<void()> onApply) {
    if (!Popup::init(340.f, 175.f, "GJ_square02.png")) return false;

    m_onApply = std::move(onApply);
    setTitle("Run Seed", "goldFont.fnt", 0.7f, 18.f);

    const float centerX = m_size.width / 2.f;

    m_input = TextInput::create(260.f, "Leave empty for random");
    m_input->setPosition({centerX, 112.f});
    m_input->setMaxCharCount(64);

    auto current = utils::string::trim(Mod::get()->getSettingValue<std::string>("run-seed"));
    if (current.empty()) {
        current = RouletteManager::get()->getRunSeed();
    }
    m_input->setString(current, false);
    m_mainLayer->addChild(m_input, 2);

    auto* rowMenu = CCMenu::create();
    rowMenu->setContentSize({300.f, 32.f});
    rowMenu->setPosition({centerX, 70.f});
    rowMenu->setLayout(RowLayout::create()->setGap(6.f)->setAxisAlignment(AxisAlignment::Center));
    m_mainLayer->addChild(rowMenu, 2);

    auto addRowBtn = [this, rowMenu](const char* text, int width, const char* bg, SEL_MenuHandler cb) {
        auto* spr = ButtonSprite::create(text, width, true, "goldFont.fnt", bg, 26.f, 0.42f);
        rowMenu->addChild(CCMenuItemSpriteExtra::create(spr, this, cb));
    };

    addRowBtn("Random", 64, "GJ_button_04.png", menu_selector(SeedPopup::onRandom));
    addRowBtn("Copy", 54, "GJ_button_04.png", menu_selector(SeedPopup::onCopy));
    addRowBtn("Paste", 54, "GJ_button_04.png", menu_selector(SeedPopup::onPaste));
    addRowBtn("Clear", 54, "GJ_button_06.png", menu_selector(SeedPopup::onClear));

    rowMenu->updateLayout();

    auto* saveBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Apply", 90, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.5f),
        this,
        menu_selector(SeedPopup::onSave)
    );

    saveBtn->setPosition({centerX, 28.f});
    m_buttonMenu->addChild(saveBtn);

    return true;
}

void SeedPopup::onRandom(CCObject*) {
    auto num = utils::random::generate<uint32_t>(uint32_t{100000}, uint32_t{1000000});
    std::string seed = fmt::format("DR-{}", num);

    m_input->setString(seed, false);
    clipboard::write(seed);

    Notification::create(fmt::format("Generated {} (copied!)", seed), NotificationIcon::Success)->show();
}

void SeedPopup::onCopy(CCObject*) {
    auto seed = utils::string::trim(m_input->getString());
    if (seed.empty()) {
        Notification::create("No seed entered!", NotificationIcon::Warning)->show();
        return;
    }

    clipboard::write(seed);

    Notification::create(fmt::format("Copied seed: {}", seed), NotificationIcon::Success)->show();
}

void SeedPopup::onPaste(CCObject*) {
    auto pasted = utils::string::trim(clipboard::read());

    if (pasted.empty()) {
        Notification::create("Clipboard is empty!", NotificationIcon::Warning)->show();
        return;
    }

    if (pasted.size() > 64) {
        Notification::create("Clipboard text is too long for a seed!", NotificationIcon::Warning)->show();
        return;
    }

    m_input->setString(pasted, false);

    Notification::create("Pasted seed!", NotificationIcon::Success)->show();
}

void SeedPopup::onClear(CCObject*) {
    m_input->setString("", false);
}

void SeedPopup::onSave(CCObject*) {
    auto seed = utils::string::trim(m_input->getString());
    Mod::get()->setSettingValue<std::string>("run-seed", seed);
    RouletteManager::get()->syncSettings();

    if (m_onApply) m_onApply();

    Notification::create(seed.empty() ? "Seed cleared (random rolls)" : fmt::format("Seed set: {}", seed), NotificationIcon::Success)->show();

    this->onClose(nullptr);
}