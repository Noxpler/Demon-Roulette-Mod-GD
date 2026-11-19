#include "RoulettePopup.hpp"
#include "RollingLayer.hpp"

#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/general.hpp>

using namespace cocos2d;
using namespace geode::prelude;

namespace {

void setBtnEnabled(CCMenuItemSpriteExtra* btn, bool enabled) {
    btn->setEnabled(enabled);
    if (auto* rgba = typeinfo_cast<CCRGBAProtocol*>(btn->getNormalImage())) {
        rgba->setOpacity(enabled ? 255 : 115);
    }
}

}

RoulettePopup* RoulettePopup::create() {
    auto* popup = new RoulettePopup();
    if (popup && popup->init()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool RoulettePopup::init() {
    if (!Popup::init(450.0f, 300.0f, "GJ_square02.png")) return false;

    RouletteManager* mgr = RouletteManager::get();
    mgr->syncSettings();
    setTitle("Demon Roulette", "goldFont.fnt", 0.72f, 20.0f);

    const float cardWidth = 420.0f;
    const float centerX = m_size.width / 2.0f;
    const float stripY = m_size.height - 52.0f;
    const float reelY = 186.0f;
    const float reelHeight = 80.0f;
    const float progressY = 104.0f;

    auto* stripBg = NineSlice::create("square02b_001.png");
    stripBg->setContentSize({cardWidth, 28.0f});
    stripBg->setColor({16, 20, 34});
    stripBg->setOpacity(195);
    stripBg->setPosition({centerX, stripY});
    m_mainLayer->addChild(stripBg);

    m_filterLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_filterLabel->setAnchorPoint({0.0f, 0.5f});
    m_filterLabel->setPosition({centerX - cardWidth / 2.0f + 10.0f, stripY});
    m_mainLayer->addChild(m_filterLabel);

    auto* historySpr = CCSprite::createWithSpriteFrameName("GJ_statsBtn_001.png");
    historySpr->setScale(0.55f);
    auto* historyBtn = CCMenuItemSpriteExtra::create(historySpr, this, menu_selector(RoulettePopup::onOpenHistory));
    historyBtn->setPosition({centerX + cardWidth / 2.0f - 68.0f, stripY});
    m_buttonMenu->addChild(historyBtn);

    auto* refreshSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
    refreshSpr->setScale(0.55f);
    auto* refreshBtn = CCMenuItemSpriteExtra::create(refreshSpr, this, menu_selector(RoulettePopup::onRefreshList));
    refreshBtn->setPosition({centerX + cardWidth / 2.0f - 42.0f, stripY});
    m_buttonMenu->addChild(refreshBtn);

    auto* settingsSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
    settingsSpr->setScale(0.55f);
    auto* settingsBtn = CCMenuItemSpriteExtra::create(settingsSpr, this, menu_selector(RoulettePopup::onOpenSettings));
    settingsBtn->setPosition({centerX + cardWidth / 2.0f - 16.0f, stripY});
    m_buttonMenu->addChild(settingsBtn);

    auto* reelBg = NineSlice::create("square02b_001.png");
    reelBg->setContentSize({cardWidth, reelHeight});
    reelBg->setColor({12, 15, 26});
    reelBg->setOpacity(220);
    reelBg->setPosition({centerX, reelY});
    m_mainLayer->addChild(reelBg);

    m_rollingLayer = RollingLayer::create({cardWidth - 10.0f, reelHeight - 10.0f});
    m_rollingLayer->setPosition({centerX - (cardWidth - 10.0f) / 2.0f, reelY - (reelHeight - 10.0f) / 2.0f});
    m_mainLayer->addChild(m_rollingLayer, 2);

    CCDrawNode* markers = CCDrawNode::create();
    CCPoint topTri[3] = {
        {centerX - 6.0f, reelY + reelHeight / 2.0f - 1.0f},
        {centerX + 6.0f, reelY + reelHeight / 2.0f - 1.0f},
        {centerX, reelY + reelHeight / 2.0f - 9.0f}
    };
    CCPoint botTri[3] = {
        {centerX - 6.0f, reelY - reelHeight / 2.0f + 1.0f},
        {centerX + 6.0f, reelY - reelHeight / 2.0f + 1.0f},
        {centerX, reelY - reelHeight / 2.0f + 9.0f}
    };
    markers->drawPolygon(topTri, 3, {1.0f, 0.82f, 0.25f, 1.0f}, 0, {0, 0, 0, 0});
    markers->drawPolygon(botTri, 3, {1.0f, 0.82f, 0.25f, 1.0f}, 0, {0, 0, 0, 0});
    m_mainLayer->addChild(markers, 5);

    auto* progressBg = NineSlice::create("square02b_001.png");
    progressBg->setContentSize({cardWidth, 68.0f});
    progressBg->setColor({16, 20, 34});
    progressBg->setOpacity(205);
    progressBg->setPosition({centerX, progressY});
    m_mainLayer->addChild(progressBg);

    const float leftEdge = centerX - cardWidth / 2.0f + 12.0f;
    m_targetLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_targetLabel->setAnchorPoint({0.0f, 0.5f});
    m_targetLabel->setPosition({leftEdge, progressY + 19.0f});
    m_mainLayer->addChild(m_targetLabel);

    m_progressLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_progressLabel->setAnchorPoint({0.0f, 0.5f});
    m_progressLabel->setPosition({leftEdge, progressY});
    m_mainLayer->addChild(m_progressLabel);

    CCLayerColor* barTrack = CCLayerColor::create({10, 12, 22, 235}, m_progressBarWidth, 10.0f);
    barTrack->setPosition({leftEdge, progressY - 22.0f});
    m_mainLayer->addChild(barTrack);

    m_progressFill = CCLayerColor::create({80, 225, 115, 255}, 0.0f, 8.0f);
    m_progressFill->setPosition({leftEdge + 1.0f, progressY - 21.0f});
    m_mainLayer->addChild(m_progressFill, 2);

    m_goBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Play Level", 88, true, "goldFont.fnt", "GJ_button_01.png", 32.0f, 0.45f),
        this, menu_selector(RoulettePopup::onPlay)
    );
    m_goBtn->setPosition({centerX + cardWidth / 2.0f - 54.0f, progressY});
    m_buttonMenu->addChild(m_goBtn);

    CCMenu* actionsMenu = CCMenu::create();
    actionsMenu->setContentSize({cardWidth, 42.0f});
    actionsMenu->setAnchorPoint({0.5f, 0.5f});
    actionsMenu->setPosition({centerX, 36.0f});
    actionsMenu->setLayout(RowLayout::create()->setGap(8.0f)->setAxisAlignment(AxisAlignment::Center));
    m_mainLayer->addChild(actionsMenu);

    m_startBtnSpr = ButtonSprite::create("Start", 74, true, "goldFont.fnt", "GJ_button_01.png", 30.0f, 0.48f);
    m_startBtn = CCMenuItemSpriteExtra::create(m_startBtnSpr, this, menu_selector(RoulettePopup::onSpin));
    actionsMenu->addChild(m_startBtn);

    m_stopBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Stop", 68, true, "goldFont.fnt", "GJ_button_06.png", 30.0f, 0.48f),
        this, menu_selector(RoulettePopup::onStop)
    );
    actionsMenu->addChild(m_stopBtn);

    m_saveBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Save", 68, true, "goldFont.fnt", "GJ_button_04.png", 30.0f, 0.48f),
        this, menu_selector(RoulettePopup::onSave)
    );
    actionsMenu->addChild(m_saveBtn);

    m_loadBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Load Save", 80, true, "goldFont.fnt", "GJ_button_02.png", 30.0f, 0.44f),
        this, menu_selector(RoulettePopup::onLoadSave)
    );
    actionsMenu->addChild(m_loadBtn);

    m_restartBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Restart", 74, true, "goldFont.fnt", "GJ_button_06.png", 30.0f, 0.46f),
        this, menu_selector(RoulettePopup::onRestart)
    );
    actionsMenu->addChild(m_restartBtn);

    actionsMenu->updateLayout();

    std::string selfID = Mod::get()->getID();
    Ref<RoulettePopup> self = this;
    m_settingsListener = SettingChangedEventV3().listen(
        [self, selfID](std::string_view modID, std::string_view, std::shared_ptr<SettingV3>) {
            if (modID == selfID && self && self->getParent() && !self->m_isRolling) {
                self->refreshUI();
            }
        },
        10
    );

    auto winSize = CCDirector::get()->getWinSize();
    if (winSize.width < m_size.width + 16.0f) {
        m_mainLayer->setScale((winSize.width - 16.0f) / m_size.width);
    }

    refreshUI();
    return true;
}

void RoulettePopup::refreshUI() {
    RouletteManager* mgr = RouletteManager::get();
    bool isAredl = (mgr->getSource() == DemonSource::AREDL);

    m_title->setString(isAredl ? "Demon Roulette - AREDL" : "Demon Roulette - Pointercrate");
    m_title->limitLabelWidth(360.0f, 0.72f, 0.35f);

    std::string twoPText = mgr->isIncludeTwoPlayer() ? "2P: On" : "2P: Off";
    m_filterLabel->setString(fmt::format("Range: {} | {} | Goal: {}%", mgr->getRangeSummary(), twoPText, mgr->getGoalPercent()).c_str());
    m_filterLabel->limitLabelWidth(316.0f, 0.31f, 0.14f);
    m_filterLabel->setColor(isAredl ? ccColor3B{255, 165, 150} : ccColor3B{145, 220, 255});

    const auto& target = mgr->getActiveTarget();
    int pct = mgr->getCurrentPercent();
    int goalPct = mgr->getGoalPercent();
    int streak = mgr->getStreak();
    int best = mgr->getBestStreak();
    int skips = mgr->getSkipsUsed();
    std::string skipSuffix = skips > 0 ? fmt::format("   |   Skips: {}", skips) : "";

    std::string nextGoalLine = fmt::format(
        "Next Goal: {}%   |   Streak: {}   |   Best: {}{}",
        goalPct, streak, best, skipSuffix
    );

    if (mgr->hasActiveTarget() && target.has_value()) {
        std::string targetTitle = target->position > 0
            ? fmt::format("#{} {} (ID: {})", target->position, target->name, target->levelID)
            : fmt::format("{} (ID: {})", target->name, target->levelID);
        m_targetLabel->setString(targetTitle.c_str());
        m_targetLabel->setColor({255, 255, 255});
        m_targetLabel->limitLabelWidth(292.0f, 0.38f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Progress: {}% / {}%   |   Streak: {}   |   Best: {}{}", pct, goalPct, streak, best, skipSuffix).c_str()
        );
    } else if (mgr->isRouletteFinished()) {
        m_targetLabel->setString("100% Demon Roulette Completed!");
        m_targetLabel->setColor({255, 225, 95});
        m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Goal: 100% Done!   |   Streak: {}   |   Best: {}{}", streak, best, skipSuffix).c_str()
        );
    } else if (mgr->isStopped()) {
        m_targetLabel->setString("Run Stopped (Progress Saved)");
        m_targetLabel->setColor({255, 200, 130});
        m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);
        m_progressLabel->setString(nextGoalLine.c_str());
    } else {
        if (streak > 0) {
            std::string nextText = (mgr->getProgressionMode() == ProgressionMode::IncrementalPercent)
                ? fmt::format("Goal Reached! Press Next for {}%!", goalPct)
                : std::string("Level Complete! Press Next to Roll!");
            m_targetLabel->setString(nextText.c_str());
            m_targetLabel->setColor({140, 255, 165});
        } else {
            m_targetLabel->setString("No Active Target - Press Start to Roll!");
            m_targetLabel->setColor({205, 215, 235});
        }
        m_targetLabel->limitLabelWidth(292.0f, 0.35f, 0.14f);
        m_progressLabel->setString(nextGoalLine.c_str());
    }
    m_progressLabel->limitLabelWidth(292.0f, 0.40f, 0.14f);

    float barRatio = 0.0f;
    if (goalPct > 0) {
        barRatio = std::clamp(static_cast<float>(pct) / static_cast<float>(goalPct), 0.0f, 1.0f);
    }
    m_progressFill->setContentSize({std::max(0.0f, (m_progressBarWidth - 2.0f) * barRatio), 8.0f});
    m_progressFill->setColor(pct >= goalPct ? ccColor3B{255, 215, 70} : ccColor3B{80, 225, 115});

    if (!m_isRolling && m_rollingLayer) {
        m_rollingLayer->showIdle(mgr->hasActiveTarget() ? target : std::nullopt, mgr->getSourceName());
    }

    updateButtons();
}

void RoulettePopup::updateButtons() {
    RouletteManager* mgr = RouletteManager::get();
    bool hasTarget = mgr->hasActiveTarget();
    bool busy = m_isRolling || mgr->isFetching();

    if (hasTarget) {
        m_startBtnSpr->setString("Reroll");
    } else if (mgr->getStreak() > 0 && !mgr->isRouletteFinished()) {
        m_startBtnSpr->setString("Next");
    } else {
        m_startBtnSpr->setString("Start");
    }

    bool rerollLocked = hasTarget && mgr->isStrictMode();
    setBtnEnabled(m_startBtn, !busy && !rerollLocked);
    setBtnEnabled(m_goBtn, !busy && hasTarget);
    setBtnEnabled(m_stopBtn, !busy && (hasTarget || mgr->getStreak() > 0));
    setBtnEnabled(m_saveBtn, !busy && (hasTarget || mgr->getStreak() > 0));
    setBtnEnabled(m_loadBtn, !busy && mgr->hasSavedRun());
    setBtnEnabled(m_restartBtn, !busy && (hasTarget || mgr->getStreak() > 0 || mgr->isStopped()));
}

void RoulettePopup::openSummary(const char* title) {
    MDPopup::create(
        title,
        RouletteManager::get()->summaryMarkdown(),
        "Close",
        "Copy Stats",
        [](bool copyBtn) {
            if (!copyBtn) return;
            clipboard::write(RouletteManager::get()->summaryText());
            Notification::create("Run stats copied to clipboard!", NotificationIcon::Success)->show();
        }
    )->show();
}

void RoulettePopup::onOpenSettings(CCObject*) {
    geode::openSettingsPopup(Mod::get(), false);
}

void RoulettePopup::onOpenHistory(CCObject*) {
    if (!m_isRolling) openSummary("Run History & Stats");
}

void RoulettePopup::onRefreshList(CCObject*) {
    RouletteManager* mgr = RouletteManager::get();
    if (m_isRolling || mgr->isFetching()) return;

    m_targetLabel->setString(fmt::format("Refreshing {} demon list...", mgr->getSourceName()).c_str());
    m_targetLabel->setColor({255, 225, 130});
    m_targetLabel->limitLabelWidth(292.0f, 0.35f, 0.14f);

    Ref<RoulettePopup> self = this;
    mgr->refreshList([self](bool ok) {
        if (!self || !self->getParent()) return;
        Notification::create(
            ok ? "Demon list refreshed!" : "Failed to refresh list from API.",
            ok ? NotificationIcon::Success : NotificationIcon::Error
        )->show();
        self->refreshUI();
    });
}

void RoulettePopup::onSpin(CCObject*) {
    RouletteManager* mgr = RouletteManager::get();
    if (m_isRolling || mgr->isFetching()) return;
    if (mgr->hasActiveTarget() && mgr->isStrictMode()) return;

    m_isRolling = true;
    updateButtons();
    m_targetLabel->setString(fmt::format("Fetching {} list...", mgr->getSourceName()).c_str());
    m_targetLabel->setColor({255, 225, 130});
    m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

    Ref<RoulettePopup> self = this;
    mgr->spin([self, mgr](std::optional<DemonEntry> chosen) {
        if (!self || !self->getParent()) return;

        if (!chosen) {
            self->m_isRolling = false;
            self->refreshUI();
            FLAlertLayer::create(
                "Demon Roulette",
                fmt::format(
                    "No levels from {} matched your current filters.\nTry widening Rank Range or enabling 2-Player levels in Settings.",
                    mgr->getSourceName()
                ),
                "OK"
            )->show();
            return;
        }

        self->m_targetLabel->setString(fmt::format("Rolling {}...", mgr->getSourceName()).c_str());
        self->m_targetLabel->setColor({255, 225, 130});
        self->m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

        DemonEntry picked = *chosen;
        self->m_rollingLayer->spin(picked, 2.5f, [self, mgr, picked]() {
            if (!self || !self->getParent()) return;

            self->m_isRolling = false;
            self->refreshUI();

            if (mgr->shouldAutoNavigate()) {
                self->m_progressLabel->setString(fmt::format("Opening {} (#{})...", picked.name, picked.position).c_str());
                self->m_progressLabel->limitLabelWidth(292.0f, 0.38f, 0.16f);
                self->runAction(CCSequence::create(
                    CCDelayTime::create(0.75f),
                    CallFuncExt::create([self] {
                        if (self && self->getParent()) {
                            self->onPlay(nullptr);
                        }
                    }),
                    nullptr
                ));
            }
        });
    });
}

void RoulettePopup::onPlay(CCObject*) {
    RouletteManager* mgr = RouletteManager::get();
    if (!mgr->hasActiveTarget()) return;

    int levelID = mgr->getTargetLevelID();
    Notification::create(fmt::format("Opening {}...", mgr->getActiveTarget()->name), NotificationIcon::Loading, 1.0f)->show();

    Ref<RoulettePopup> self = this;
    mgr->openTargetLevel([self, levelID](bool ok) {
        if (ok && self && self->getParent()) {
            self->onClose(nullptr);
        } else if (!ok) {
            Notification::create(fmt::format("Failed to open level ID {}.", levelID), NotificationIcon::Error)->show();
        }
    });
}

void RoulettePopup::onStop(CCObject*) {
    if (m_isRolling) return;
    RouletteManager* mgr = RouletteManager::get();
    bool hadProgress = mgr->getStreak() > 0 || mgr->hasActiveTarget();
    mgr->stopRun();
    Notification::create("Run stopped & progress saved.", NotificationIcon::Info)->show();
    refreshUI();
    if (hadProgress) openSummary("Run Summary");
}

void RoulettePopup::onSave(CCObject*) {
    if (m_isRolling) return;
    if (RouletteManager::get()->saveRun()) {
        Notification::create("Roulette progress saved!", NotificationIcon::Success)->show();
        refreshUI();
    }
}

void RoulettePopup::onLoadSave(CCObject*) {
    if (m_isRolling) return;
    RouletteManager* mgr = RouletteManager::get();
    if (!mgr->loadSavedRun()) {
        Notification::create("No saved run found.", NotificationIcon::Warning)->show();
        return;
    }

    if (mgr->hasActiveTarget()) {
        Notification::create(
            fmt::format("Loaded Save: {} (Streak {})", mgr->getActiveTarget()->name, mgr->getStreak()),
            NotificationIcon::Success
        )->show();
    } else {
        Notification::create(
            fmt::format("Loaded Save (Streak {})", mgr->getStreak()),
            NotificationIcon::Success
        )->show();
    }
    refreshUI();
}

void RoulettePopup::onRestart(CCObject*) {
    if (m_isRolling) return;
    RouletteManager* mgr = RouletteManager::get();
    if (!mgr->hasActiveTarget() && mgr->getStreak() == 0) {
        mgr->restartRun();
        refreshUI();
        return;
    }

    Ref<RoulettePopup> self = this;
    geode::createQuickPopup(
        "Restart Roulette Run",
        fmt::format(
            "Reset your current streak (<cy>{}</c>) and clear your active target?\n(Your <cg>Best Streak: {}</c> will be kept.)",
            mgr->getStreak(), mgr->getBestStreak()
        ),
        "Cancel", "Restart",
        [self](FLAlertLayer*, bool btn2) {
            if (btn2 && self && self->getParent()) {
                RouletteManager::get()->restartRun();
                Notification::create("Roulette run restarted.", NotificationIcon::Info)->show();
                self->refreshUI();
            }
        }
    );
}
