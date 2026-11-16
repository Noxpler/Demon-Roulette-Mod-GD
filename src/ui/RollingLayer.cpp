#include "RollingLayer.hpp"
#include "../manager/RouletteManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/FMODSound.hpp>
#include <Geode/fmod/fmod.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <algorithm>
#include <cmath>
#include <random>

using namespace cocos2d;
using namespace geode;

RollingLayer* RollingLayer::create(CCSize size) {
    auto* layer = new RollingLayer();
    if (layer && layer->init(size)) {
        layer->autorelease();
        return layer;
    }
    delete layer;
    return nullptr;
}

bool RollingLayer::init(CCSize size) {
    if (!CCLayer::init()) return false;

    m_size = size;
    this->setContentSize(size);

    auto* stencil = CCDrawNode::create();
    CCPoint rect[4] = {
        ccp(0.f, 0.f),
        ccp(size.width, 0.f),
        ccp(size.width, size.height),
        ccp(0.f, size.height)
    };
    stencil->drawPolygon(rect, 4, ccc4f(1, 1, 1, 1), 0, ccc4f(0, 0, 0, 0));

    m_clipper = CCClippingNode::create(stencil);
    m_clipper->setContentSize(size);
    m_clipper->setPosition(ccp(0.f, 0.f));
    addChild(m_clipper);

    m_container = CCNode::create();
    m_clipper->addChild(m_container);
    m_container->setPosition(ccp(size.width / 2.f, size.height / 2.f));

    scheduleUpdate();
    return true;
}

namespace {
int s_cachedTargetID = 0;
DemonEntry s_cachedLeft;
DemonEntry s_cachedRight;

void playWheelEffect(char const* file, float pitch, float volumeScale) {
    if (!RouletteManager::get()->isWheelSfxEnabled()) return;
    auto* engine = FMODAudioEngine::sharedEngine();
    if (!engine) return;

    if (PlayLayer::get() && engine->m_system) {
        float sfxVol = engine->m_sfxVolume;
        if (sfxVol <= 0.001f) return;
        if (auto* sound = engine->preloadEffect(file); sound && sound->m_sound) {
            FMOD::Channel* ch = nullptr;
            if (engine->m_system->playSound(sound->m_sound, nullptr, true, &ch) == FMOD_OK && ch) {
                ch->setVolume(sfxVol * volumeScale);
                ch->setPitch(pitch);
                ch->setPaused(false);
                return;
            }
        }
    }

    engine->playEffect(file, pitch, 0.0f, volumeScale);
}
}

void RollingLayer::showIdleState(const std::optional<DemonEntry>& activeTarget, const std::string& modeName) {
    if (m_hasLandedReel && activeTarget.has_value() && m_landedTargetID == activeTarget->levelID) {
        return;
    }

    m_animating = false;
    m_hasLandedReel = false;
    m_landedTargetID = 0;
    m_onFinished = nullptr;
    m_container->stopAllActions();
    m_container->setScale(1.0f);
    m_container->removeAllChildren();
    m_items.clear();

    if (activeTarget.has_value()) {
        DemonEntry leftEntry;
        DemonEntry rightEntry;
        if (s_cachedTargetID == activeTarget->levelID) {
            leftEntry = s_cachedLeft;
            rightEntry = s_cachedRight;
        } else {
            const auto& entries = RouletteManager::get()->getEntries();
            if (!entries.empty()) {
                size_t n = entries.size();
                size_t seed = static_cast<size_t>(std::max(1, activeTarget->levelID));
                leftEntry = entries[seed % n];
                rightEntry = entries[(seed * 7 + 3) % n];
            } else {
                leftEntry.name = modeName;
                leftEntry.source = activeTarget->source;
                rightEntry.name = modeName;
                rightEntry.source = activeTarget->source;
            }
        }

        DemonEntry preview[3] = { leftEntry, *activeTarget, rightEntry };
        for (size_t i = 0; i < 3; ++i) {
            bool isSide = (i != 1);
            auto* card = createCardNode(preview[i], isSide);
            float x = (static_cast<float>(i) - 1.0f) * STRIDE;
            card->setPosition(ccp(x, 0.f));
            if (isSide) {
                card->setScale(0.92f);
            }
            m_container->addChild(card);
        }
        m_container->setPosition(ccp(m_size.width / 2.f, m_size.height / 2.f));
        return;
    }

    auto* mgr = RouletteManager::get();
    std::string centerPrompt = (mgr->getStreak() > 0 && !mgr->isRouletteFinished())
        ? "Press Next!"
        : "Press Start!";
    for (int i = -1; i <= 1; ++i) {
        DemonEntry dummy;
        dummy.name = (i == 0) ? centerPrompt : modeName;
        dummy.position = 0;
        dummy.source = modeName;
        auto* card = createCardNode(dummy, i != 0);
        card->setPosition(ccp(static_cast<float>(i) * STRIDE, 0.f));
        if (i != 0) card->setScale(0.92f);
        m_container->addChild(card);
    }
    m_container->setPosition(ccp(m_size.width / 2.f, m_size.height / 2.f));
}

void RollingLayer::setReelItems(const std::vector<DemonEntry>& items, size_t centerIndex) {
    m_items = items;
    m_container->stopAllActions();
    m_container->setScale(1.0f);
    m_container->removeAllChildren();

    for (size_t i = 0; i < m_items.size(); ++i) {
        auto* card = createCardNode(m_items[i], false);
        float x = static_cast<float>(i) * STRIDE;
        card->setPosition(ccp(x, 0.f));
        m_container->addChild(card);
    }

    float centerOffset = static_cast<float>(centerIndex) * STRIDE;
    m_container->setPosition(ccp(m_size.width / 2.f - centerOffset, m_size.height / 2.f));
}

void RollingLayer::spinToTarget(const std::vector<DemonEntry>& pool,
                                const DemonEntry& chosen,
                                float duration,
                                std::function<void()> onFinished) {
    if (pool.empty()) {
        if (onFinished) onFinished();
        return;
    }

    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, pool.size() - 1);

    constexpr size_t TOTAL_CARDS = 34;
    constexpr size_t START_CARD = 2;
    constexpr size_t TARGET_CARD = 28;

    std::vector<DemonEntry> reel;
    reel.reserve(TOTAL_CARDS);
    for (size_t i = 0; i < TOTAL_CARDS; ++i) {
        if (i == TARGET_CARD) {
            reel.push_back(chosen);
        } else {
            reel.push_back(pool[dist(rng)]);
        }
    }

    s_cachedTargetID = chosen.levelID;
    s_cachedLeft = reel[TARGET_CARD - 1];
    s_cachedRight = reel[TARGET_CARD + 1];

    setReelItems(reel, START_CARD);

    m_animating = true;
    m_hasLandedReel = false;
    m_landedTargetID = chosen.levelID;
    m_duration = std::max(0.5f, duration);
    m_elapsed = 0.0f;
    m_startX = m_container->getPositionX();
    m_targetX = m_size.width / 2.f - static_cast<float>(TARGET_CARD) * STRIDE;
    m_lastCardIndex = -1;
    m_onFinished = std::move(onFinished);
}

CCNode* RollingLayer::createCardNode(const DemonEntry& entry, bool placeholder) {
    auto* card = CCNode::create();
    card->setContentSize(CCSizeMake(CARD_WIDTH, CARD_HEIGHT));

    bool isAredl = (entry.source == "AREDL");
    ccColor3B accent = isAredl ? ccc3(235, 95, 85) : ccc3(85, 195, 255);
    ccColor3B bgColor = placeholder ? ccc3(24, 28, 42) : ccc3(32, 38, 58);

    auto* frame = NineSlice::create("square02b_001.png");
    frame->setContentSize(CCSizeMake(CARD_WIDTH, CARD_HEIGHT));
    frame->setColor(accent);
    frame->setOpacity(placeholder ? 110 : 210);
    frame->setPosition(ccp(0.f, 0.f));
    card->addChild(frame);

    auto* inner = NineSlice::create("square02b_001.png");
    inner->setContentSize(CCSizeMake(CARD_WIDTH - 4.f, CARD_HEIGHT - 4.f));
    inner->setColor(bgColor);
    inner->setOpacity(placeholder ? 185 : 245);
    inner->setPosition(ccp(0.f, 0.f));
    card->addChild(inner);

    auto* name = CCLabelBMFont::create(entry.name.c_str(), "bigFont.fnt");
    name->limitLabelWidth(CARD_WIDTH - 14.f, 0.38f, 0.14f);
    name->setPosition(ccp(0.f, 9.f));
    if (placeholder) name->setOpacity(150);
    card->addChild(name);

    std::string subText = entry.position > 0
        ? fmt::format("#{}  |  {}", entry.position, entry.source)
        : entry.source;
    auto* pos = CCLabelBMFont::create(subText.c_str(), "goldFont.fnt");
    pos->limitLabelWidth(CARD_WIDTH - 16.f, 0.42f, 0.18f);
    pos->setPosition(ccp(0.f, -10.f));
    if (placeholder) pos->setOpacity(150);
    card->addChild(pos);

    return card;
}

void RollingLayer::update(float dt) {
    if (!m_animating) return;

    m_elapsed += dt;
    float t = std::min(1.0f, m_elapsed / m_duration);
    float eased = 1.0f - std::pow(1.0f - t, 4.0f);

    float newX = m_startX + (m_targetX - m_startX) * eased;
    m_container->setPositionX(newX);

    int cardIndex = static_cast<int>(std::abs(newX - m_startX) / STRIDE + 0.5f);
    if (cardIndex != m_lastCardIndex) {
        playTickSFX();
        m_lastCardIndex = cardIndex;
    }

    if (t >= 1.0f) {
        m_animating = false;
        m_hasLandedReel = true;
        m_container->setPositionX(m_targetX);
        playLandSFX();
        auto* finish = CCSequence::create(
            CCScaleTo::create(0.06f, 1.04f),
            CCScaleTo::create(0.06f, 1.0f),
            nullptr
        );
        m_container->runAction(finish);
        if (m_onFinished) {
            auto cb = std::move(m_onFinished);
            m_onFinished = nullptr;
            cb();
        }
    }
}

void RollingLayer::playTickSFX() {
    playWheelEffect("counter003.ogg", 1.15f, 0.55f);
}

void RollingLayer::playLandSFX() {
    playWheelEffect("crystal01.ogg", 1.0f, 0.75f);
}
