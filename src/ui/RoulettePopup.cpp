#include "RoulettePopup.hpp"
#include "RollingLayer.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/general.hpp>

using namespace cocos2d;
using namespace geode::prelude;

RoulettePopup* RoulettePopup::create() {
    auto* popup = new RoulettePopup();
    if (popup && popup->init()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

RoulettePopup::~RoulettePopup() {
    if (m_listenerToken != 0) {
        RouletteManager::get()->removeStateListener(m_listenerToken);
        m_listenerToken = 0;
    }
}

bool RoulettePopup::init() {
    if (!Popup::init(450.0f, 300.0f, "GJ_square02.png")) return false;

    auto* mgr = RouletteManager::get();
    mgr->syncSettings();

    this->setTitle("Demon Roulette", "goldFont.fnt", 0.72f, 20.0f);

    const float cardWidth = 420.0f;
    const float centerX = m_size.width / 2.0f;

    const float stripY = m_size.height - 52.0f;
    auto* stripBg = NineSlice::create("square02b_001.png");
    stripBg->setContentSize(CCSizeMake(cardWidth, 28.0f));
    stripBg->setColor(ccc3(16, 20, 34));
    stripBg->setOpacity(195);
    stripBg->setPosition(ccp(centerX, stripY));
    m_mainLayer->addChild(stripBg);

    m_modeFilterLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_modeFilterLabel->setAnchorPoint(ccp(0.0f, 0.5f));
    m_modeFilterLabel->setPosition(ccp(centerX - cardWidth / 2.0f + 10.0f, stripY));
    m_mainLayer->addChild(m_modeFilterLabel);

    auto* historySpr = CCSprite::createWithSpriteFrameName("GJ_statsBtn_001.png");
    if (!historySpr) historySpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    if (!historySpr) historySpr = CCSprite::create("GJ_button_04.png");
    historySpr->setScale(0.55f);
    auto* historyBtn = CCMenuItemSpriteExtra::create(
        historySpr, this, menu_selector(RoulettePopup::onOpenHistory)
    );
    historyBtn->setPosition(ccp(centerX + cardWidth / 2.0f - 68.0f, stripY));
    m_buttonMenu->addChild(historyBtn);

    auto* refreshSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
    if (!refreshSpr) refreshSpr = CCSprite::createWithSpriteFrameName("GJ_replayBtn_001.png");
    if (!refreshSpr) refreshSpr = CCSprite::create("GJ_button_04.png");
    refreshSpr->setScale(0.55f);
    auto* refreshBtn = CCMenuItemSpriteExtra::create(
        refreshSpr, this, menu_selector(RoulettePopup::onRefreshList)
    );
    refreshBtn->setPosition(ccp(centerX + cardWidth / 2.0f - 42.0f, stripY));
    m_buttonMenu->addChild(refreshBtn);

    auto* settingsSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
    if (!settingsSpr) settingsSpr = CCSprite::create("GJ_button_04.png");
    settingsSpr->setScale(0.55f);
    auto* settingsBtn = CCMenuItemSpriteExtra::create(
        settingsSpr, this, menu_selector(RoulettePopup::onOpenSettings)
    );
    settingsBtn->setPosition(ccp(centerX + cardWidth / 2.0f - 16.0f, stripY));
    m_buttonMenu->addChild(settingsBtn);

    const float reelY = 186.0f;
    const float reelHeight = 80.0f;

    auto* reelBg = NineSlice::create("square02b_001.png");
    reelBg->setContentSize(CCSizeMake(cardWidth, reelHeight));
    reelBg->setColor(ccc3(12, 15, 26));
    reelBg->setOpacity(220);
    reelBg->setPosition(ccp(centerX, reelY));
    m_mainLayer->addChild(reelBg);

    m_rollingLayer = RollingLayer::create(CCSizeMake(cardWidth - 10.0f, reelHeight - 10.0f));
    m_rollingLayer->setPosition(ccp(centerX - (cardWidth - 10.0f) / 2.0f, reelY - (reelHeight - 10.0f) / 2.0f));
    m_mainLayer->addChild(m_rollingLayer, 2);

    auto* markers = CCDrawNode::create();
    const float topTip = reelY + reelHeight / 2.0f - 9.0f;
    const float topBase = reelY + reelHeight / 2.0f - 1.0f;
    CCPoint topTri[3] = {
        ccp(centerX - 6.0f, topBase),
        ccp(centerX + 6.0f, topBase),
        ccp(centerX, topTip)
    };
    markers->drawPolygon(topTri, 3, ccc4f(1.0f, 0.82f, 0.25f, 1.0f), 0, ccc4f(0, 0, 0, 0));

    const float botTip = reelY - reelHeight / 2.0f + 9.0f;
    const float botBase = reelY - reelHeight / 2.0f + 1.0f;
    CCPoint botTri[3] = {
        ccp(centerX - 6.0f, botBase),
        ccp(centerX + 6.0f, botBase),
        ccp(centerX, botTip)
    };
    markers->drawPolygon(botTri, 3, ccc4f(1.0f, 0.82f, 0.25f, 1.0f), 0, ccc4f(0, 0, 0, 0));
    m_mainLayer->addChild(markers, 5);

    const float progressY = 104.0f;
    const float progressHeight = 68.0f;

    auto* progressBg = NineSlice::create("square02b_001.png");
    progressBg->setContentSize(CCSizeMake(cardWidth, progressHeight));
    progressBg->setColor(ccc3(16, 20, 34));
    progressBg->setOpacity(205);
    progressBg->setPosition(ccp(centerX, progressY));
    m_mainLayer->addChild(progressBg);

    const float leftEdge = centerX - cardWidth / 2.0f + 12.0f;

    m_targetLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_targetLabel->setAnchorPoint(ccp(0.0f, 0.5f));
    m_targetLabel->setPosition(ccp(leftEdge, progressY + 19.0f));
    m_mainLayer->addChild(m_targetLabel);

    m_progressLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_progressLabel->setAnchorPoint(ccp(0.0f, 0.5f));
    m_progressLabel->setPosition(ccp(leftEdge, progressY));
    m_mainLayer->addChild(m_progressLabel);

    auto* barTrack = CCLayerColor::create(ccc4(10, 12, 22, 235), m_progressBarWidth, 10.0f);
    barTrack->setPosition(ccp(leftEdge, progressY - 22.0f));
    m_mainLayer->addChild(barTrack);

    m_progressFill = CCLayerColor::create(ccc4(80, 225, 115, 255), 0.0f, 8.0f);
    m_progressFill->setPosition(ccp(leftEdge + 1.0f, progressY - 21.0f));
    m_mainLayer->addChild(m_progressFill, 2);

    m_statusLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_statusLabel->setAnchorPoint(ccp(0.0f, 0.5f));
    m_statusLabel->setPosition(ccp(leftEdge, progressY - 29.0f));
    m_statusLabel->setVisible(false);
    m_mainLayer->addChild(m_statusLabel);

    auto* goSpr = ButtonSprite::create("Play Level", 88, true, "goldFont.fnt", "GJ_button_01.png", 32.0f, 0.45f);
    m_goBtn = CCMenuItemSpriteExtra::create(
        goSpr, this, menu_selector(RoulettePopup::onGoToLevel)
    );
    m_goBtn->setPosition(ccp(centerX + cardWidth / 2.0f - 54.0f, progressY));
    m_buttonMenu->addChild(m_goBtn);

    auto* actionsMenu = CCMenu::create();
    actionsMenu->setContentSize(CCSizeMake(cardWidth, 42.0f));
    actionsMenu->setAnchorPoint(ccp(0.5f, 0.5f));
    actionsMenu->setPosition(ccp(centerX, 36.0f));
    actionsMenu->setLayout(
        RowLayout::create()
            ->setGap(8.0f)
            ->setAxisAlignment(AxisAlignment::Center)
    );
    m_mainLayer->addChild(actionsMenu);

    m_startBtnSpr = ButtonSprite::create("Start", 74, true, "goldFont.fnt", "GJ_button_01.png", 30.0f, 0.48f);
    m_startBtn = CCMenuItemSpriteExtra::create(
        m_startBtnSpr, this, menu_selector(RoulettePopup::onStartOrSpin)
    );
    actionsMenu->addChild(m_startBtn);

    auto* stopSpr = ButtonSprite::create("Stop", 68, true, "goldFont.fnt", "GJ_button_06.png", 30.0f, 0.48f);
    m_stopBtn = CCMenuItemSpriteExtra::create(
        stopSpr, this, menu_selector(RoulettePopup::onStop)
    );
    actionsMenu->addChild(m_stopBtn);

    auto* saveSpr = ButtonSprite::create("Save", 68, true, "goldFont.fnt", "GJ_button_04.png", 30.0f, 0.48f);
    m_saveBtn = CCMenuItemSpriteExtra::create(
        saveSpr, this, menu_selector(RoulettePopup::onSave)
    );
    actionsMenu->addChild(m_saveBtn);

    auto* loadSpr = ButtonSprite::create("Load Save", 80, true, "goldFont.fnt", "GJ_button_02.png", 30.0f, 0.44f);
    m_loadBtn = CCMenuItemSpriteExtra::create(
        loadSpr, this, menu_selector(RoulettePopup::onLoadSave)
    );
    actionsMenu->addChild(m_loadBtn);

    auto* restartSpr = ButtonSprite::create("Restart", 74, true, "goldFont.fnt", "GJ_button_06.png", 30.0f, 0.46f);
    m_restartBtn = CCMenuItemSpriteExtra::create(
        restartSpr, this, menu_selector(RoulettePopup::onRestart)
    );
    actionsMenu->addChild(m_restartBtn);

    actionsMenu->updateLayout();

    Ref<RoulettePopup> self = this;
    m_listenerToken = mgr->addStateListener([self]() {
        if (self && self->getParent() && !self->m_isRolling) {
            self->refreshUI();
        }
    });

    if (auto* dir = CCDirector::get()) {
        auto winSize = dir->getWinSize();
        if (m_mainLayer && !m_mainLayer->isIgnoreAnchorPointForPosition() && winSize.width < m_size.width + 16.0f) {
            m_mainLayer->setScale((winSize.width - 16.0f) / m_size.width);
        }
    }

    refreshUI();
    return true;
}

void RoulettePopup::refreshUI() {
    auto* mgr = RouletteManager::get();
    bool isAredl = (mgr->getSource() == DemonSource::AREDL);
    std::string modeName = mgr->getSourceName();

    if (m_title) {
        m_title->setString(isAredl ? "Demon Roulette - AREDL" : "Demon Roulette - Pointercrate");
        m_title->limitLabelWidth(360.0f, 0.72f, 0.35f);
    }

    std::string rangeText = mgr->getRangeSummary();
    std::string twoPText = mgr->isIncludeTwoPlayer() ? "2P: On" : "2P: Off";
    std::string goalText = fmt::format("Goal: {}%", mgr->getGoalPercent());
    std::string countText = mgr->getEntries().empty()
        ? ""
        : fmt::format(" ({})", mgr->getFilteredEntries().size());

    m_modeFilterLabel->setString(
        fmt::format("Range: {} | {} | {}{}", rangeText, twoPText, goalText, countText).c_str()
    );
    m_modeFilterLabel->limitLabelWidth(316.0f, 0.31f, 0.14f);
    m_modeFilterLabel->setColor(isAredl ? ccc3(255, 165, 150) : ccc3(145, 220, 255));

    const auto& target = mgr->getActiveTarget();
    int pct = mgr->getCurrentPercent();
    int goalPct = mgr->getGoalPercent();
    int streak = mgr->getStreak();
    int best = mgr->getBestStreak();
    int skips = mgr->getSkipsUsed();
    std::string skipSuffix = skips > 0 ? fmt::format("   |   Skips: {}", skips) : "";

    if (mgr->hasActiveTarget() && target.has_value()) {
        std::string targetTitle = target->position > 0
            ? fmt::format("#{} {} (ID: {})", target->position, target->name, target->levelID)
            : fmt::format("{} (ID: {})", target->name, target->levelID);
        m_targetLabel->setString(targetTitle.c_str());
        m_targetLabel->setColor(ccc3(255, 255, 255));
        m_targetLabel->limitLabelWidth(292.0f, 0.38f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Progress: {}% / {}%   |   Streak: {}   |   Best: {}{}", pct, goalPct, streak, best, skipSuffix).c_str()
        );
        m_progressLabel->limitLabelWidth(292.0f, 0.40f, 0.14f);
    } else if (mgr->isRouletteFinished()) {
        m_targetLabel->setString("100% Demon Roulette Completed!");
        m_targetLabel->setColor(ccc3(255, 225, 95));
        m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Goal: 100% Done!   |   Streak: {}   |   Best: {}{}", streak, best, skipSuffix).c_str()
        );
        m_progressLabel->limitLabelWidth(292.0f, 0.40f, 0.14f);
    } else if (mgr->isStopped()) {
        m_targetLabel->setString("Run Stopped (Progress Saved)");
        m_targetLabel->setColor(ccc3(255, 200, 130));
        m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Next Goal: {}%   |   Streak: {}   |   Best: {}{}", goalPct, streak, best, skipSuffix).c_str()
        );
        m_progressLabel->limitLabelWidth(292.0f, 0.40f, 0.14f);
    } else {
        if (streak > 0) {
            std::string nextText = (mgr->getProgressionMode() == ProgressionMode::IncrementalPercent)
                ? fmt::format("Goal Reached! Press Next for {}%!", goalPct)
                : std::string("Level Complete! Press Next to Roll!");
            m_targetLabel->setString(nextText.c_str());
            m_targetLabel->setColor(ccc3(140, 255, 165));
        } else {
            m_targetLabel->setString("No Active Target - Press Start to Roll!");
            m_targetLabel->setColor(ccc3(205, 215, 235));
        }
        m_targetLabel->limitLabelWidth(292.0f, 0.35f, 0.14f);

        m_progressLabel->setString(
            fmt::format("Next Goal: {}%   |   Streak: {}   |   Best: {}{}", goalPct, streak, best, skipSuffix).c_str()
        );
        m_progressLabel->limitLabelWidth(292.0f, 0.40f, 0.14f);
    }

    float barRatio = goalPct > 0
        ? std::clamp(static_cast<float>(pct) / static_cast<float>(goalPct), 0.0f, 1.0f)
        : 0.0f;
    float fillWidth = (m_progressBarWidth - 2.0f) * barRatio;
    m_progressFill->setContentSize(CCSizeMake(std::max(0.0f, fillWidth), 8.0f));
    m_progressFill->setColor(pct >= goalPct ? ccc3(255, 215, 70) : ccc3(80, 225, 115));

    if (!m_isRolling && m_rollingLayer) {
        m_rollingLayer->showIdleState(mgr->hasActiveTarget() ? target : std::nullopt, modeName);
    }

    updateActionButtons();
}

void RoulettePopup::updateActionButtons() {
    auto* mgr = RouletteManager::get();
    bool hasTarget = mgr->hasActiveTarget();
    bool hasSave = mgr->hasSavedRun();
    bool busy = m_isRolling || mgr->isFetching();

    if (m_startBtnSpr) {
        if (hasTarget) {
            m_startBtnSpr->setString("Reroll");
        } else if (mgr->getStreak() > 0 && !mgr->isRouletteFinished()) {
            m_startBtnSpr->setString("Next");
        } else {
            m_startBtnSpr->setString("Start");
        }
    }

    auto setEnabledVisual = [](CCMenuItemSpriteExtra* btn, bool enabled) {
        if (!btn) return;
        btn->setEnabled(enabled);
        if (auto* rgba = typeinfo_cast<CCRGBAProtocol*>(btn->getNormalImage())) {
            rgba->setOpacity(enabled ? 255 : 115);
        }
    };

    bool rerollLocked = hasTarget && mgr->isStrictMode();
    setEnabledVisual(m_startBtn, !busy && !rerollLocked);
    setEnabledVisual(m_goBtn, !busy && hasTarget);
    setEnabledVisual(m_stopBtn, !busy && (hasTarget || mgr->getStreak() > 0));
    setEnabledVisual(m_saveBtn, !busy && (hasTarget || mgr->getStreak() > 0));
    setEnabledVisual(m_loadBtn, !busy && hasSave);
    setEnabledVisual(m_restartBtn, !busy && (hasTarget || mgr->getStreak() > 0 || mgr->isStopped()));
}

void RoulettePopup::showRunSummaryPopup(char const* title) {
    auto* mgr = RouletteManager::get();
    MDPopup::create(
        title,
        mgr->buildSummaryMarkdown(),
        "Close",
        "Copy Stats",
        [](bool copyBtn) {
            if (!copyBtn) return;
            clipboard::write(RouletteManager::get()->buildSummaryPlainText());
            Notification::create("Run stats copied to clipboard!", NotificationIcon::Success)->show();
        }
    )->show();
}

void RoulettePopup::onOpenSettings(CCObject*) {
    geode::openSettingsPopup(Mod::get(), false);
}

void RoulettePopup::onOpenHistory(CCObject*) {
    if (m_isRolling) return;
    showRunSummaryPopup("Run History & Stats");
}

void RoulettePopup::onRefreshList(CCObject*) {
    auto* mgr = RouletteManager::get();
    if (m_isRolling || mgr->isFetching()) return;

    m_targetLabel->setString(fmt::format("Refreshing {} demon list...", mgr->getSourceName()).c_str());
    m_targetLabel->limitLabelWidth(292.0f, 0.35f, 0.14f);

    Ref<RoulettePopup> self = this;
    mgr->refreshList([self](bool ok) {
        if (!self || !self->getParent()) return;
        if (ok) {
            Notification::create("Demon list refreshed!", NotificationIcon::Success)->show();
        } else {
            Notification::create("Failed to refresh list from API.", NotificationIcon::Error)->show();
        }
        self->refreshUI();
    });
}

void RoulettePopup::onStartOrSpin(CCObject*) {
    auto* mgr = RouletteManager::get();
    if (m_isRolling || mgr->isFetching()) return;
    if (mgr->hasActiveTarget() && mgr->isStrictMode()) return;

    m_isRolling = true;
    updateActionButtons();

    m_targetLabel->setString(fmt::format("Fetching {} list...", mgr->getSourceName()).c_str());
    m_targetLabel->setColor(ccc3(255, 225, 130));
    m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

    Ref<RoulettePopup> self = this;
    mgr->spin([self, mgr](std::optional<DemonEntry> chosen) {
        if (!self || !self->getParent()) return;

        if (!chosen.has_value()) {
            self->m_isRolling = false;
            self->refreshUI();
            FLAlertLayer::create(
                "Demon Roulette",
                fmt::format(
                    "No levels from {} matched your current filters.\nTry enabling 'All Levels' or 'Include 2-Player Levels' in Settings.",
                    mgr->getSourceName()
                ),
                "OK"
            )->show();
            return;
        }

        auto pool = mgr->getFilteredEntries();
        if (pool.empty()) pool.push_back(*chosen);

        self->m_targetLabel->setString(fmt::format("Rolling {}...", mgr->getSourceName()).c_str());
        self->m_targetLabel->limitLabelWidth(292.0f, 0.36f, 0.14f);

        DemonEntry picked = *chosen;
        self->m_rollingLayer->spinToTarget(pool, picked, 2.5f, [self, mgr, picked]() {
            if (!self || !self->getParent()) return;

            self->m_isRolling = false;
            self->refreshUI();

            if (mgr->shouldAutoNavigate()) {
                self->m_progressLabel->setString(
                    fmt::format("Opening {} (#{})...", picked.name, picked.position).c_str()
                );
                self->m_progressLabel->limitLabelWidth(292.0f, 0.38f, 0.16f);

                auto* seq = CCSequence::create(
                    CCDelayTime::create(0.75f),
                    CCCallFunc::create(self.data(), callfunc_selector(RoulettePopup::triggerAutoNavigate)),
                    nullptr
                );
                self->runAction(seq);
            }
        });
    });
}

void RoulettePopup::triggerAutoNavigate() {
    onGoToLevel(nullptr);
}

void RoulettePopup::onGoToLevel(CCObject*) {
    auto* mgr = RouletteManager::get();
    if (!mgr->hasActiveTarget()) return;

    int levelID = mgr->getTargetLevelID();
    std::string levelName = mgr->getActiveTarget()->name;

    Notification::create(fmt::format("Opening {}...", levelName), NotificationIcon::Loading, 1.0f)->show();

    Ref<RoulettePopup> self = this;
    mgr->openTargetLevel([self, levelID](bool ok) {
        if (ok && self && self->getParent()) {
            self->onClose(nullptr);
        } else if (!ok) {
            Notification::create(
                fmt::format("Failed to open level ID {}.", levelID),
                NotificationIcon::Error
            )->show();
        }
    });
}

void RoulettePopup::onStop(CCObject*) {
    if (m_isRolling) return;
    auto* mgr = RouletteManager::get();
    bool hadProgress = mgr->getStreak() > 0 || mgr->hasActiveTarget();
    mgr->stopRun();
    Notification::create("Run stopped & progress saved.", NotificationIcon::Info)->show();
    refreshUI();
    if (hadProgress) {
        showRunSummaryPopup("Run Summary");
    }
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
    auto* mgr = RouletteManager::get();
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
    auto* mgr = RouletteManager::get();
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
            mgr->getStreak(),
            mgr->getBestStreak()
        ),
        "Cancel",
        "Restart",
        [self](FLAlertLayer*, bool btn2) {
            if (btn2 && self && self->getParent()) {
                RouletteManager::get()->restartRun();
                Notification::create("Roulette run restarted.", NotificationIcon::Info)->show();
                self->refreshUI();
            }
        }
    );
}
