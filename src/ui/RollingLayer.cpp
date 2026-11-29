#include "RollingLayer.hpp"
#include <Geode/ui/NineSlice.hpp>
#include <optional>
#include <algorithm>
#include <cmath>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/FMODSound.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/fmod/fmod.hpp>

using namespace geode::prelude;

namespace {
    constexpr float CARD_WIDTH = 128.f;
    constexpr float CARD_HEIGHT = 56.f;
    constexpr float CARD_GAP = 8.f;
    constexpr float CARD_STEP = CARD_WIDTH + CARD_GAP;

    CCNode* makeCard(const std::optional<DemonEntry>& entry, bool highlight) {
        auto* card = NineSlice::create("square02b_001.png");
        card->setContentSize({CARD_WIDTH, CARD_HEIGHT});
        card->setColor(highlight ? ccColor3B{36, 48, 78} : ccColor3B{24, 30, 50});
        card->setOpacity(highlight ? 245 : 210);

        auto* title = CCLabelBMFont::create(
            entry ? entry->name.c_str() : "???",
            "bigFont.fnt"
        );
        title->setPosition({CARD_WIDTH / 2.f, 36.f});
        title->limitLabelWidth(CARD_WIDTH - 14.f, 0.34f, 0.14f);
        card->addChild(title);

        auto* sub = CCLabelBMFont::create(
            entry ? fmt::format("#{}", entry->position).c_str() : "Ready",
            "goldFont.fnt"
        );
        sub->setPosition({CARD_WIDTH / 2.f, 16.f});
        sub->setScale(0.45f);
        card->addChild(sub);

        return card;
    }

    void playSfx(const char* file, float pitch, float vol) {
        if (!Mod::get()->getSettingValue<bool>("wheel-sfx")) return;
        auto* engine = FMODAudioEngine::sharedEngine();
        if (!engine) return;

        if (PlayLayer::get() && engine->m_system) {
            if (auto* snd = engine->preloadEffect(file); snd && snd->m_sound) {
                FMOD::Channel* ch = nullptr;
                if (engine->m_system->playSound(snd->m_sound, nullptr, true, &ch) == FMOD_OK && ch) {

                ch->setVolume(engine->m_sfxVolume * vol);
                ch->setPitch(pitch);
                ch->setPaused(false);
                return;
            }
        }
    }

    engine->playEffect(file, pitch, 0.f, vol);
    }
}

RollingLayer* RollingLayer::create(CCSize size) {
    auto* ret = new RollingLayer();
    if (ret && ret->init(size)) {
        ret->autorelease();
        return ret;
    }

    delete ret;
    return nullptr;
}

bool RollingLayer::init(CCSize size) {
    if (!CCLayer::init()) return false;
    setContentSize(size);

    auto* stencil = CCDrawNode::create();
    CCPoint rect[4] = {{0.f, 0.f}, {size.width, 0.f}, {size.width, size.height}, {0.f, size.height}};
    stencil->drawPolygon(rect, 4, {1, 1, 1, 1}, 0, {0, 0, 0, 0});

    m_clipper = CCClippingNode::create(stencil);
    m_clipper->setContentSize(size);
    addChild(m_clipper);

    m_container = CCNode::create();
    m_container->setPosition({size.width / 2.f, size.height / 2.f});
    m_clipper->addChild(m_container);

    return true;
}

void RollingLayer::showIdle(const std::optional<DemonEntry>& target, const std::optional<DemonEntry>& left, const std::optional<DemonEntry>& right) {
    if (m_animating) return;
    m_container->removeAllChildren();
    m_container->setPosition({getContentSize().width /2.f, getContentSize().height / 2.f});

    for (int i = -1; i <= 1; ++i) {
        std::optional<DemonEntry> cardEntry = (i == 0) ? target : (i < 0 ? left : right);
        auto* card = makeCard(cardEntry, i == 0 && target.has_value());
        card->setPosition({i * CARD_STEP, 0.f});
        m_container->addChild(card);
    }
}

void RollingLayer::spin(const std::vector<DemonEntry>& cards, std::function<void()> onDone) {
    unscheduleUpdate();
    m_container->removeAllChildren();
    m_winnerCard = nullptr;
    m_onDone = std::move(onDone);

    const float centerX = getContentSize().width / 2.f;
    const float centerY = getContentSize().height / 2.f;

    for (size_t i = 0; i < cards.size(); ++i) {
        bool isWinner = (i == 28);
        auto* card = makeCard(cards[i], isWinner);
        card->setPosition({static_cast<float>(i) * CARD_STEP, 0.f});
        m_container->addChild(card);
        if (isWinner) m_winnerCard = card;
    }

    m_startX = centerX - 1.f * CARD_STEP;
    m_targetX = centerX - 28.f * CARD_STEP;
    m_container->setPosition({m_startX, centerY});

    m_lastTickIdx = static_cast<int>(std::round((centerX - m_startX) / CARD_STEP));

    m_elapsed = 0.f;
    m_animating = true;
    scheduleUpdate();
}

void RollingLayer::update(float dt) {
    if (!m_animating) return;

    m_elapsed += dt;
    float t = std::min(1.f, m_elapsed / m_duration);
    float eased = 1.f - std::pow(1.f - t, 4.f);

    float posX = m_startX + (m_targetX - m_startX) * eased;
    m_container->setPositionX(posX);

    const float centerX = getContentSize().width / 2.f;
    int currentIdx = static_cast<int>(std::round((centerX - posX) / CARD_STEP));
    if (currentIdx != m_lastTickIdx) {
        m_lastTickIdx = currentIdx;
        // @geode-ignore(unknown-resource)
        playSfx("counter003.ogg", 1.15f, 0.55f);
    }

    if (t >= 1.f) {
        m_animating = false;
        unscheduleUpdate();
        // @geode-ignore(unknown-resource)
        playSfx("crystal01.ogg", 1.0f, 0.70f);

        if (m_winnerCard) {
            m_winnerCard->runAction(CCSequence::create(
                CCScaleTo::create(0.10f, 1.08f),
                CCScaleTo::create(0.12f, 1.00f),
                nullptr
            ));
        }

        auto cb = std::move(m_onDone);
        m_onDone = nullptr;
        if (cb) cb();
    }
}