#include "RoulettePopup.hpp"
#include "../manager/RouletteManager.hpp"
#include "../manager/LevelOpener.hpp"
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <algorithm>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/string.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/utils/general.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/utils/random.hpp>
#include "SeedPopup.hpp"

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
    const float leftEdge = centerX - cardwidth / 2.f + 12.f;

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

    // progress label
    m_progressLabel = CCLabelBMFont::create("Progress: 0% / 100% | Streak: 0", "goldFont.fnt");
    m_progressLabel->setAnchorPoint({0.f, 0.5f});
    m_progressLabel->setPosition({leftEdge, 104.f});
    m_progressLabel->limitLabelWidth(292.f, 0.38f, 0.16f);
    m_mainLayer->addChild(m_progressLabel, 2);

    // manual play (open level) button
    m_playButton = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Play Level", 99, true, "goldFont.fnt", "GJ_button_01.png", 32.f, 0.45f),
        this, menu_selector(RoulettePopup::onPlay)
    );
    m_playButton->setPosition({centerX + cardwidth / 2.f - 64.f, 104.f});
    m_buttonMenu->addChild(m_playButton);

    // progress bar
    auto* barTrack = CCLayerColor::create({10, 12, 22, 235}, m_progressBarWidth, 10.f);
    barTrack->setPosition({leftEdge, 82.f});
    m_mainLayer->addChild(barTrack, 2);

    m_progressFill = CCLayerColor::create({80, 225, 115, 255}, 0.f, 8.f);
    m_progressFill->setPosition({leftEdge + 1.f, 83.f});
    m_mainLayer->addChild(m_progressFill, 3);

    // top strip filter summary label (your source, range, etc)
    m_filterLabel = CCLabelBMFont::create("Source: AREDL | Mode: Completion", "bigFont.fnt");
    m_filterLabel->setAnchorPoint({0.f, 0.5f});
    m_filterLabel->setPosition({leftEdge, m_size.height - 52.f});
    m_filterLabel->limitLabelWidth(284.f, 0.40f, 0.16f);
    m_mainLayer->addChild(m_filterLabel, 2);

    // top right icon helper (settings, refresh and history button)
    auto addIconBtn = [this](const char* frame, float scale, CCPoint pos, SEL_MenuHandler cb) {
        auto* spr = CCSprite::createWithSpriteFrameName(frame);
        if (!spr) return;
        spr->setScale(scale);

        auto* btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition(pos);
        m_buttonMenu->addChild(btn);
    };

    const float topBtnY = m_size.height - 52.f;
    const float rightEdge = centerX + cardwidth / 2.f - 18.f;

    addIconBtn("GJ_optionsBtn_001.png", 0.45f, {rightEdge, topBtnY}, menu_selector(RoulettePopup::onOpenSettings));
    addIconBtn("GJ_updateBtn_001.png", 0.45f, {rightEdge - 26.f, topBtnY}, menu_selector(RoulettePopup::onRefreshList));
    addIconBtn("GJ_sMagicIcon_001.png", 0.75f, {rightEdge - 78.f, topBtnY}, menu_selector(RoulettePopup::onOpenSeed));
    addIconBtn("GJ_statsBtn_001.png", 0.45f, {rightEdge - 52.f, topBtnY}, menu_selector(RoulettePopup::onOpenHistory));

    m_rollingLayer = RollingLayer::create({410.f, 70.f});
    m_rollingLayer->setPosition({centerX - 205.f, 186.f - 35.f});
    m_mainLayer->addChild(m_rollingLayer, 2);

    auto* markers = CCDrawNode::create();
    CCPoint topTri[3] = {{centerX - 6.f, 224.f}, {centerX + 6.f, 224.f}, {centerX, 216.f}};
    CCPoint botTri[3] = {{centerX - 6.f, 148.f}, {centerX + 6.f, 148.f}, {centerX, 156.f}};
    markers->drawPolygon(topTri, 3, {1.f, 0.84f, 0.25f, 1.f}, 0, {0, 0, 0, 0});
    markers->drawPolygon(botTri, 3, {1.f, 0.84f, 0.25f, 1.f}, 0, {0, 0, 0, 0});
    m_mainLayer->addChild(markers, 5);

    std::string selfID = Mod::get()->getID();
    Ref<RoulettePopup> self = this;
    m_settingsListener = SettingChangedEventV3().listen(
        [self, selfID](std::string_view modID, std::string_view, std::shared_ptr<SettingV3>) {
            if (modID == selfID && self && self->getParent()) {
                RouletteManager::get()->syncSettings();
                self->refreshUI();
            }
        }
    );

    refreshUI();
    updateButtons();

    return true;
}

void RoulettePopup::refreshUI(bool syncWheel) {
    auto* mgr = RouletteManager::get();
    int pct = mgr->getCurrentPercent();
    int goalPct = mgr->getGoalPercent();

    if (m_targetLabel) {
        if (auto& target = mgr->getActiveTarget()) {
            auto* saved = GameLevelManager::sharedState()->getSavedLevel(target->levelID);
            bool downloaded = saved && !saved->m_levelString.empty();
            std::string dlTag = downloaded ? "" : " [Not Downloaded]";

            m_targetLabel->setString(fmt::format("#{} {} (ID: {}){}", target->position, target->name, target->levelID, dlTag).c_str());
            m_targetLabel->setColor(downloaded ? ccColor3B{255, 255, 255} : ccColor3B{255, 210, 120});
        } else if (mgr->isRouletteFinished()) {
            m_targetLabel->setString("Roulette Complete! Press Reset for a new run");
            m_targetLabel->setColor({255, 255, 255});
        } else {
            m_targetLabel->setString("No Active Target - Press Start!");
            m_targetLabel->setColor({255, 255, 255});
        }
        m_targetLabel->limitLabelWidth(292.f, 0.35f, 0.14f);
    }

    if (m_progressLabel) {
        m_progressLabel->setString(fmt::format("Progress: {}% / {}% | Streak: {} (Best: {})", pct, goalPct, mgr->getStreak(), mgr->getBestStreak()).c_str());
        m_progressLabel->limitLabelWidth(292.f, 0.38f, 0.16f);
    }

    if (syncWheel && m_rollingLayer) {
        m_rollingLayer->showIdle(mgr->getActiveTarget(), mgr->getLeftCard(), mgr->getRightCard());
    }

    if (m_progressFill) {
        float ratio = goalPct > 0 ? std::clamp(float(pct) / float(goalPct), 0.f, 1.f) : 0.f;
        m_progressFill->setContentSize({std::max(0.f, (m_progressBarWidth - 2.f)* ratio), 8.f});
        m_progressFill->setColor(pct >= goalPct ? ccColor3B{255, 215, 70} : ccColor3B{80, 225, 115});
    }

    if (m_filterLabel) {
        auto* mod = Mod::get();
        auto mode = mgr->getRunMode();
        auto src = mgr->getRunSource();

        std::string range = mod->getSettingValue<bool>("use-custom-range")
            ? fmt::format("#{} - #{}", mod->getSettingValue<int64_t>("range-start"), mod->getSettingValue<int64_t>("range-end"))
            : mod->getSettingValue<std::string>("rank-preset");

        auto seed = utils::string::trim(mod->getSettingValue<std::string>("run-seed"));
        std::string seedTxt = seed.empty() ? "" : fmt::format(" | Seed: {}", seed);
        std::string lockTxt = mgr->hasActiveRun() && (src != mgr->getSource() || mode != mod->getSettingValue<std::string>("progression-mode"))
            ? " [Locked]"
            : "";

        m_filterLabel->setString(fmt::format("{} | {} | {}{}{}", src, mode, range, seedTxt, lockTxt).c_str());
        m_filterLabel->limitLabelWidth(284.f, 0.40f, 0.16f);
    }

    updateButtons();
}

void RoulettePopup::updateButtons() {
    auto* mgr = RouletteManager::get();
    bool hasTarget = mgr->getActiveTarget().has_value();
    bool hasRun = hasTarget || mgr->getStreak() > 0 || mgr->isRouletteFinished();
    bool hasSave = mgr->hasSavedRun();
    bool spinLocked = hasTarget && !mgr->canSkip();
    bool busy = m_rollingLayer && m_rollingLayer->isAnimating();

    setButtonState(m_startButton, !busy && !mgr->isRouletteFinished() && !spinLocked);
    setButtonState(m_stopButton, !busy && hasRun);
    setButtonState(m_saveButton, !busy && hasRun);
    setButtonState(m_loadButton, !busy && hasSave);
    setButtonState(m_restartButton, !busy && hasRun);
    setButtonState(m_playButton, !busy && hasTarget);
}

void RoulettePopup::onSpin(CCObject*) {
    if (m_rollingLayer && m_rollingLayer->isAnimating()) return;

    Ref<RoulettePopup> manager = this;
    RouletteManager::get()->spin([manager](std::optional<DemonEntry> picked) {
        if (!manager || !manager->getParent()) return;
        
        if (!picked) {
            auto* mgr = RouletteManager::get();

            if (mgr->getActiveTarget() && !mgr->canSkip()) {
                Notification::create("No skips remaining!", NotificationIcon::Warning)->show();
                manager->updateButtons();
           } else if (mgr->getRouletteDataCount() == 0) {
                Notification::create("Failed to load demon list!", NotificationIcon::Error)->show();
            } else {
                FLAlertLayer::create("No Levels", "No demons matched your current filters.", "OK")->show();
            }
            return;
        }

        auto cards = RouletteManager::get()->buildSpinCards(*picked);

        if (Mod::get()->getSettingValue<bool>("instant-spin")) {
            if (cards.size() >= 30) {
                RouletteManager::get()->setWheelNeighbors(cards[27], cards[29]);
            }

            manager->refreshUI(true);

            if (Mod::get()->getSettingValue<bool>("wheel-sfx")) {
                if (auto* engine = FMODAudioEngine::sharedEngine()) {
                    // @geode-ignore(unknown-resource)
                    engine->playEffect("crystal01.ogg", 1.f, 0.f, 0.70f);
                }
            }

            if (Mod::get()->getSettingValue<bool>("auto-navigate")) {
                manager->onPlay(nullptr);
            }

            return;
        }

        if (manager->m_targetLabel) {
            manager->m_targetLabel->setString("Spinning...");
            manager->m_targetLabel->limitLabelWidth(292.f, 0.35f, 0.14f);
        }

        manager->m_rollingLayer->spin(cards, [manager, cards]() {
            if (!manager || !manager->getParent()) return;
            if (cards.size() >= 30) {
                RouletteManager::get()->setWheelNeighbors(cards[27], cards[29]);
            }

            manager->refreshUI(false);

            if (Mod::get()->getSettingValue<bool>("auto-navigate")) {
                manager->runAction(CCSequence::create(
                    CCDelayTime::create(0.75f),
                    CallFuncExt::create([manager] {
                        if (manager && manager->getParent()) manager->onPlay(nullptr);
                    }),
                    nullptr
                ));
            }
        });

        manager->updateButtons(); // lock buttons while spinning
    });
}

void RoulettePopup::onOpenHistory(CCObject*) {
    auto* mgr = RouletteManager::get();
    std::string md = mgr->summaryMarkdown();
    std::string plain = mgr->summaryText();

    MDPopup::create("Run History", md, "Close", "Copy Stats", [plain](bool copyBtn) {
        if (!copyBtn) return;
        clipboard::write(plain);
        Notification::create("Copied!", NotificationIcon::Success)->show();
    })->show();
}

void RoulettePopup::onRefreshList(CCObject*) {
    Ref<RoulettePopup> self = this;
    Notification::create("Refreshing demon list...", NotificationIcon::Info)->show();
    RouletteManager::get()->fetchRouletteData([self](bool ok) {
        if (!self || !self->getParent()) return;
        Notification::create(
            ok ? "List updated!" : "Failed to refresh list!",
            ok ? NotificationIcon::Success : NotificationIcon::Error
        )->show();
        self->refreshUI();
    }, true);
}

void RoulettePopup::onOpenSettings(CCObject*) {
    geode::openSettingsPopup(Mod::get(), false);
}

void RoulettePopup::onPlay(CCObject*) {
    if (auto& target = RouletteManager::get()->getActiveTarget()) {
        LevelOpener::get()->openLevel(target->levelID);
        this->onClose(nullptr);
    }
}

void RoulettePopup::onStop(CCObject*) {
    Ref<RoulettePopup> self = this;
    geode::createQuickPopup(
        "Stop Run", "Stop your current run?", "Cancel", "Stop",
        [self](FLAlertLayer*, bool btn2) {
            if (btn2 && self && self->getParent()) {
                auto* mgr = RouletteManager::get();
                bool archived = mgr->getStreak() > 0;
                mgr->stopRun();
                self->refreshUI();
                
                Notification::create(
                    archived ? "Run stopped and archived to History!" : "Run stopped!",
                    NotificationIcon::Success
                )->show();
            }
        }
    );
}

void RoulettePopup::onSave(CCObject*) {
    RouletteManager::get()->saveManualSnapshot();
    refreshUI();
    Notification::create("Saved current run!", NotificationIcon::Success)->show();
}

void RoulettePopup::onLoadSave(CCObject*) {
    if (RouletteManager::get()->loadManualSnapshot()) {
        refreshUI();
        Notification::create("Loaded saved run!", NotificationIcon::Success)->show();
    } else {
        Notification::create("No saved run found.", NotificationIcon::Warning)->show();
    }
}

void RoulettePopup::onRestart(CCObject*) {
    Ref<RoulettePopup> self = this;
    geode::createQuickPopup(
        "Restart Run", "Reset your streak?", "Cancel", "Restart",
        [self](FLAlertLayer*, bool btn2) {
            if (btn2 && self && self->getParent()) {
                auto* mgr = RouletteManager::get();
                bool archived = mgr->getStreak() > 0;
                mgr->stopRun();
                self->refreshUI();
                
                Notification::create(
                    archived ? "Run stopped and archived to History!" : "Run stopped!",
                    NotificationIcon::Success
                )->show();
            }
        }
    );
}

void RoulettePopup::onOpenSeed(CCObject*) {
    Ref<RoulettePopup> self = this;
    SeedPopup::create([self]() {
        if (self && self->getParent()) {
            self->refreshUI();
        }
    })->show();
}