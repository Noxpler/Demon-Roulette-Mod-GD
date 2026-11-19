#include "RollingLayer.hpp"
#include "../manager/RouletteManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/FMODSound.hpp>
#include <Geode/fmod/fmod.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <algorithm>
#include <cmath>

using namespace cocos2d;
using namespace geode;

namespace {

void playSfx(const char* file, float pitch, float volumeScale) {
    if (!RouletteManager::get()->isWheelSfxEnabled()) return;
    FMODAudioEngine* engine = FMODAudioEngine::sharedEngine();
    if (!engine) return;

    if (PlayLayer::get() && engine->m_system) {
        float sfxVol = engine->m_sfxVolume;
        if (sfxVol <= 0.001f) return;
        if (FMODSound* sound = engine->preloadEffect(file); sound && sound->m_sound) {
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
    setContentSize(size);

    CCDrawNode* stencil = CCDrawNode::create();
    CCPoint rect[4] = {
        {0.f, 0.f},
        {size.width, 0.f},
        {size.width, size.height},
        {0.f, size.height}
    };
    stencil->drawPolygon(rect, 4, {1, 1, 1, 1}, 0, {0, 0, 0, 0});

    m_clipper = CCClippingNode::create(stencil);
    m_clipper->setContentSize(size);
    m_clipper->setPosition({0.f, 0.f});
    addChild(m_clipper);

    m_container = CCNode::create();
    m_clipper->addChild(m_container);
    m_container->setPosition({size.width / 2.f, size.height / 2.f});
    return true;
}

void RollingLayer::showIdle(const std::optional<DemonEntry>& activeTarget, const std::string& modeName) {
    if (m_landed && activeTarget.has_value() && m_landedID == activeTarget->levelID) {
        return;
    }

    unscheduleUpdate();
    m_animating = false;
    m_landed = false;
    m_landedID = 0;
    m_onDone = nullptr;
    m_container->stopAllActions();
    m_container->setScale(1.0f);
    m_container->removeAllChildren();

    RouletteManager* mgr = RouletteManager::get();
    if (activeTarget.has_value()) {
        DemonEntry leftEntry;
        DemonEntry rightEntry;
        if (!mgr->getNeighbors(activeTarget->levelID, leftEntry, rightEntry)) {
            const auto& entries = mgr->getEntries();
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
            CCNode* card = makeCard(preview[i], isSide);
            card->setPosition({(static_cast<float>(i) - 1.0f) * STRIDE, 0.f});
            if (isSide) card->setScale(0.92f);
            m_container->addChild(card);
        }
        m_container->setPosition({m_size.width / 2.f, m_size.height / 2.f});
        return;
    }

    std::string centerPrompt = (mgr->getStreak() > 0 && !mgr->isRouletteFinished())
        ? "Press Next!"
        : "Press Start!";
    for (int i = -1; i <= 1; ++i) {
        DemonEntry dummy;
        dummy.name = (i == 0) ? centerPrompt : modeName;
        dummy.source = modeName;
        CCNode* card = makeCard(dummy, i != 0);
        card->setPosition({static_cast<float>(i) * STRIDE, 0.f});
        if (i != 0) card->setScale(0.92f);
        m_container->addChild(card);
    }
    m_container->setPosition({m_size.width / 2.f, m_size.height / 2.f});
}

void RollingLayer::buildReel(const std::vector<DemonEntry>& items, size_t centerIndex) {
    m_container->stopAllActions();
    m_container->setScale(1.0f);
    m_container->removeAllChildren();

    for (size_t i = 0; i < items.size(); ++i) {
        CCNode* card = makeCard(items[i], false);
        card->setPosition({static_cast<float>(i) * STRIDE, 0.f});
        m_container->addChild(card);
    }

    m_container->setPosition({m_size.width / 2.f - static_cast<float>(centerIndex) * STRIDE, m_size.height / 2.f});
}

void RollingLayer::spin(const DemonEntry& chosen,
                        float duration,
                        std::function<void()> onDone) {
    constexpr size_t TOTAL_CARDS = 34;
    constexpr size_t START_CARD = 2;
    constexpr size_t TARGET_CARD = 28;

    RouletteManager* mgr = RouletteManager::get();
    std::vector<DemonEntry> reel = mgr->makeReel(chosen, TOTAL_CARDS);
    reel[TARGET_CARD] = chosen;

    mgr->setNeighbors(chosen.levelID, reel[TARGET_CARD - 1], reel[TARGET_CARD + 1]);
    buildReel(reel, START_CARD);

    m_animating = true;
    m_landed = false;
    m_landedID = chosen.levelID;
    m_duration = std::max(0.5f, duration);
    m_elapsed = 0.0f;
    m_startX = m_container->getPositionX();
    m_targetX = m_size.width / 2.f - static_cast<float>(TARGET_CARD) * STRIDE;
    m_lastCardIndex = -1;
    m_onDone = std::move(onDone);
    scheduleUpdate();
}

CCNode* RollingLayer::makeCard(const DemonEntry& entry, bool placeholder) {
    CCNode* card = CCNode::create();
    card->setContentSize({CARD_WIDTH, CARD_HEIGHT});

    bool isAredl = (entry.source == "AREDL");
    ccColor3B accent = isAredl ? ccColor3B{235, 95, 85} : ccColor3B{85, 195, 255};
    ccColor3B bgColor = placeholder ? ccColor3B{24, 28, 42} : ccColor3B{32, 38, 58};

    NineSlice* frame = NineSlice::create("square02b_001.png");
    frame->setContentSize({CARD_WIDTH, CARD_HEIGHT});
    frame->setColor(accent);
    frame->setOpacity(placeholder ? 110 : 210);
    card->addChild(frame);

    NineSlice* inner = NineSlice::create("square02b_001.png");
    inner->setContentSize({CARD_WIDTH - 4.f, CARD_HEIGHT - 4.f});
    inner->setColor(bgColor);
    inner->setOpacity(placeholder ? 185 : 245);
    card->addChild(inner);

    CCLabelBMFont* name = CCLabelBMFont::create(entry.name.c_str(), "bigFont.fnt");
    name->limitLabelWidth(CARD_WIDTH - 14.f, 0.38f, 0.14f);
    name->setPosition({0.f, 9.f});
    if (placeholder) name->setOpacity(150);
    card->addChild(name);

    std::string subText = entry.position > 0
        ? fmt::format("#{}  |  {}", entry.position, entry.source)
        : entry.source;
    CCLabelBMFont* pos = CCLabelBMFont::create(subText.c_str(), "goldFont.fnt");
    pos->limitLabelWidth(CARD_WIDTH - 16.f, 0.42f, 0.18f);
    pos->setPosition({0.f, -10.f});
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
        playTickSfx();
        m_lastCardIndex = cardIndex;
    }

    if (t >= 1.0f) {
        m_animating = false;
        m_landed = true;
        unscheduleUpdate();
        m_container->setPositionX(m_targetX);
        playLandSfx();
        m_container->runAction(CCSequence::create(
            CCScaleTo::create(0.06f, 1.04f),
            CCScaleTo::create(0.06f, 1.0f),
            nullptr
        ));
        if (m_onDone) {
            auto cb = std::move(m_onDone);
            m_onDone = nullptr;
            cb();
        }
    }
}

void RollingLayer::playTickSfx() {
    playSfx("counter003.ogg", 1.15f, 0.55f);
}

void RollingLayer::playLandSfx() {
    playSfx("crystal01.ogg", 1.0f, 0.75f);
}
