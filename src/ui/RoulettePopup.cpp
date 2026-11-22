#include "RoulettePopup.hpp"
#include "../manager/RouletteManager.hpp"
#include "../manager/LevelOpener.hpp"
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/GeodeUI.hpp>

using namespace geode::prelude;

namespace {
    void setButtonState(CCMenuItemSpriteExtra* button, bool enabled) {
        if (!button) return;
        button->setEnabled(enabled);
        if (auto* rgba = typeinfo_cast<CCRGBAProtocol*>(button->getNormalImage())) {
            rgba->setOpacity(enabled ? 255 : 115);
        }
    }
}

RoulettePopup* RoulettePopup::create() {
    auto* ret = new RoulettePopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete(ret);
    return nullptr;
}

bool RoulettePopup::init() {
    if (!Popup::init(450.f, 300.f, "GJ_square02.png")) return false;
    setTitle("Demon Roulette", "goldFont.fnt", 0.72f, 20.f);

    const float centerX = m_size.width / 2.f;
    const float cardwidth = 420.f;

    auto* actionMenu = CCMenu::create();
    actionMenu->setContentSize({cardwidth, 42.f});
    actionMenu->setAnchorPoint({0.5f, 0.5f});
    actionMenu->setPosition({centerX, 36.f});
    actionMenu->setLayout(
        RowLayout::create()->setGap(8.f)->setAxisAlignment(AxisAlignment::Center)
    );
    m_mainLayer->addChild(actionMenu, 2);

    auto addPanel = [this](CCSize size, CCPoint pos, ccColor3B color, GLubyte opacity) {
        auto* panel = NineSlice::create("square02b_001.png");
        if (!(panel)) return;
        panel->setContentSize(size);
        panel->setColor(color);
        panel->setOpacity(opacity);
        panel->setPosition(pos);
        m_mainLayer->addChild(panel, 1);
    };

    auto addButton = [this, actionMenu](const char* text, int width, const char* bg, float textScale, SEL_MenuHandler callback) -> CCMenuItemSpriteExtra* {
        auto* sprite = ButtonSprite::create(text, width, true, "goldFont.fnt", bg, 30.f, textScale);
        if (!sprite) return nullptr;
        auto* button = CCMenuItemSpriteExtra::create(sprite, this, callback);
        if (!button) return nullptr;
        actionMenu->addChild(button);
        return button;
    };

    addPanel({cardwidth, 28.0f}, {centerX, m_size.height - 52.0f}, {16, 20, 34}, 195); //top strip (run settings info - like mode, range etc)
    addPanel({cardwidth, 80.0f}, {centerX, 186.0f}, {12, 15, 26}, 220); //wheel box with the level cards
    addPanel({cardwidth, 68.0f}, {centerX, 104.0f}, {16, 20, 34}, 205); //run info/progress

    m_startButton = addButton("Start", 74, "GJ_button_01.png", 0.48f, menu_selector(RoulettePopup::onSpin));
    m_stopButton = addButton("Stop", 68, "GJ_button_06.png", 0.48f, menu_selector(RoulettePopup::onStop));
    m_saveButton = addButton("Save", 68, "GJ_button_04.png", 0.48f, menu_selector(RoulettePopup::onSave));
    m_loadButton = addButton("Load Save", 80, "GJ_button_02.png", 0.44f, menu_selector(RoulettePopup::onLoadSave));
    m_restartButton = addButton("Reset", 74, "GJ_button_06.png", 0.46f, menu_selector(RoulettePopup::onRestart));
    actionMenu->updateLayout();

    // target label (shows ur current target and its stats etc)
    m_targetLabel = CCLabelBMFont::create("No Active Target - Press Start!", "bigFont.fnt");
    m_targetLabel->setAnchorPoint({0.f, 0.5f});
    m_targetLabel->setPosition({centerX - cardwidth / 2.f + 12.f, 123.f});
    if (auto& target = RouletteManager::get()->getActiveTarget()) {
        m_targetLabel->setString(
            fmt::format("#{} {} (ID: {})", target->position, target->name, target->levelID).c_str()
        );
    }
    m_targetLabel->limitLabelWidth(292.f, 0.35f, 0.14f);
    m_mainLayer->addChild(m_targetLabel, 2);

    // manual play (open level) button
    m_playButton = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Play Level", 99, true, "goldFont.fnt", "GJ_button_01.png", 32.f, 0.45f),
        this, menu_selector(RoulettePopup::onPlay)
    );
    m_playButton->setPosition({centerX + cardwidth / 2.f - 64.f, 104.f});
    m_buttonMenu->addChild(m_playButton);

    updateButtons();

    return true;
}

void RoulettePopup::updateButtons() {
    bool hasRun = RouletteManager::get()->getActiveTarget().has_value();
    bool hasSave = false;

    setButtonState(m_startButton, true);
    setButtonState(m_stopButton, hasRun);
    setButtonState(m_saveButton, hasRun);
    setButtonState(m_loadButton, hasSave);
    setButtonState(m_restartButton, hasRun);
    setButtonState(m_playButton, hasRun);
}

void RoulettePopup::onSpin(CCObject*) {
    Ref<RoulettePopup> manager = this;
    RouletteManager::get()->spin([manager](std::optional<DemonEntry> picked) {
        if (!manager || !manager->getParent()) return;
        
        if (!picked) {
            Notification::create("Failed to load demon list!", NotificationIcon::Error)->show();
            return;
        }

        manager->m_targetLabel->setString(
            fmt::format("#{} {} (ID: {})", picked->position, picked->name, picked->levelID).c_str()
        );

        manager->m_targetLabel->limitLabelWidth(292.f, 0.35f, 0.14f);
        manager->updateButtons();
    });
}

void RoulettePopup::onOpenHistory(CCObject*) {}
void RoulettePopup::onRefreshList(CCObject*) {}
void RoulettePopup::onOpenSettings(CCObject*) {}

void RoulettePopup::onPlay(CCObject*) {
    if (auto& target = RouletteManager::get()->getActiveTarget()) {
        LevelOpener::get()->openLevel(target->levelID);
        this->onClose(nullptr);
    }
}

void RoulettePopup::onStop(CCObject*) {}
void RoulettePopup::onSave(CCObject*) {}
void RoulettePopup::onLoadSave(CCObject*) {}
void RoulettePopup::onRestart(CCObject*) {}