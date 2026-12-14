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
#include <Geode/ui/LazySprite.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <unordered_map>

using namespace geode::prelude;

namespace {
    constexpr float CARD_WIDTH = 128.f;
    constexpr float CARD_HEIGHT = 56.f;
    constexpr float CARD_GAP = 8.f;
    constexpr float CARD_STEP = CARD_WIDTH + CARD_GAP;

    ccColor3B rankBadgeColor(int pos) {
        if (pos > 0 && pos <= 75) return {215, 160, 35}; // Main list (gold)
        if (pos > 75 && pos <= 150) return {120, 95, 220}; // Extended list (purple)
        return {95, 108, 130}; // Legacy list (blue-gray (slate))
    }

    std::unordered_map<int, std::string> s_creatorCache;
    std::unordered_map<int, std::vector<WeakRef<CCLabelBMFont>>> s_pendingCreatorLabels;

    void applyCreatorLabel(CCLabelBMFont* lbl, const std::string& creator) {
        if (!lbl || creator.empty()) return;
        lbl->setString(fmt::format("by {}", creator).c_str());
        lbl->limitLabelWidth(CARD_WIDTH - 16.f, 0.48f, 0.25f);
    }

    void fetchCreatorAsync(int levelID, CCLabelBMFont* lbl) {
        if (levelID <= 0 || !lbl) return;

        if (auto it = s_creatorCache.find(levelID); it != s_creatorCache.end()) {
            applyCreatorLabel(lbl, it->second);
            return;
        }

        bool alreadyInFlight = s_pendingCreatorLabels.contains(levelID);
        s_pendingCreatorLabels[levelID].push_back(lbl);
        if (alreadyInFlight) return;

        std::string url = fmt::format("https://api.aredl.net/v2/api/aredl/levels/{}", levelID);
        std::string userAgent = fmt::format("Demon Roulette/{}", Mod::get()->getVersion().toNonVString());

        geode::async::runtime().spawnBlocking<void>([levelID, url, userAgent]() {
            auto res = geode::utils::web::WebRequest()
                .userAgent(userAgent)
                .header("Accept", "application/json")
                .timeout(asp::Duration::fromSecs(10))
                .getSync(url);
            
            std::string creator;
            if (res.ok()) {
                if (auto json = res.json(); json.isOk()) {
                    const auto& pub = json.unwrap()["publisher"];
                    creator = pub["global_name"].asString().unwrapOr("");
                    if (creator.empty()) {
                        creator = pub["username"].asString().unwrapOr("");
                    }
                }
            }

            geode::queueInMainThread([levelID, creator = std::move(creator)]() {
                if (!creator.empty()) {
                    s_creatorCache[levelID] = creator;
                }

                if (auto it = s_pendingCreatorLabels.find(levelID); it != s_pendingCreatorLabels.end()) {
                    for (auto& ref : it->second) {
                        if (auto l = ref.lock()) {
                            applyCreatorLabel(l, creator);
                        }
                    }
                    s_pendingCreatorLabels.erase(it);
                }
            });
        });
    }

    CCNode* makeCard(const std::optional<DemonEntry>& entry, bool highlight, bool loadThumb) {
        auto* card = NineSlice::create("square02b_001.png");
        card->setContentSize({CARD_WIDTH, CARD_HEIGHT});
        card->setColor(highlight ? ccColor3B{36, 48, 78} : ccColor3B{24, 30, 50});
        card->setOpacity(highlight ? 245 : 210);

        constexpr float innerW = CARD_WIDTH - 4.f;
        constexpr float innerH = CARD_HEIGHT - 4.f;

        if (loadThumb && entry && entry->levelID > 0) {
            auto* sten = NineSlice::create("square02b_001.png");
            sten->setContentSize({innerW, innerH});
            sten->setPosition({CARD_WIDTH / 2.f, CARD_HEIGHT / 2.f});
            
            auto* clipr = CCClippingNode::create(sten);
            clipr->setAlphaThreshold(0.05f);
            clipr->setContentSize({CARD_WIDTH, CARD_HEIGHT});
            card->addChild(clipr, 1);

            auto* thumb = LazySprite::create({innerW, innerH}, false);
            thumb->setPosition({CARD_WIDTH / 2.f, CARD_HEIGHT / 2.f});
            thumb->setOpacity(highlight ? 185 : 135);

            WeakRef<LazySprite> thumbRef = thumb;
            thumb->setLoadCallback([thumbRef, innerW, innerH](Result<> res) {
                auto t = thumbRef.lock();
                if (!res || !t) {
                    if (t) t->setVisible(false);
                    return;
                }

                auto rect = t->getTextureRect();
                float tw = rect.size.width;
                float th = rect.size.height;
                if (tw <= 0.f || th <= 0.f) return;

                float targetAspect = innerW / innerH;
                float srcAspect = tw / th;
                float cropW = tw;
                float cropH = th;

                if (srcAspect < targetAspect) {
                    cropH = tw / targetAspect;
                } else {
                    cropW = th * targetAspect;
                }

                float cropX = rect.origin.x + (tw - cropW) * 0.5f;
                float cropY = rect.origin.y + (th - cropH) * 0.5f;

                t->setTextureRect({cropX, cropY, cropW, cropH});
                t->setScale(innerW / cropW);
            });
            thumb->loadFromUrl(fmt::format("https://levelthumbs.prevter.me/thumbnail/{}/small", entry->levelID));
            clipr->addChild(thumb, 1);

            auto* scrim = CCLayerColor::create({10, 14, 24, highlight ? GLubyte(115) : GLubyte(145)}, innerW, innerH);
            scrim->setPosition({2.f, 2.f});
            clipr->addChild(scrim, 2);
        }

        auto* title = CCLabelBMFont::create(
            entry ? entry->name.c_str() : "???",
            "bigFont.fnt"
        );
        title->setPosition({CARD_WIDTH / 2.f, 41.f});
        title->limitLabelWidth(CARD_WIDTH - 14.f, 0.32f, 0.14f);
        card->addChild(title, 3);

        if (entry) {
            std::string creator = entry->creator;
            if (creator.empty()) {
                if (auto it = s_creatorCache.find(entry->levelID); it != s_creatorCache.end()) {
                    creator = it->second;
                } else if (auto* saved = GameLevelManager::sharedState()->getSavedLevel(entry->levelID)) {
                    creator = saved->m_creatorName;
                }
            }

            auto* byLbl = CCLabelBMFont::create("", "chatFont.fnt");
            byLbl->setPosition({CARD_WIDTH / 2.f, 27.f});
            byLbl->setColor({235, 240, 255});
            card->addChild(byLbl, 3);

            if (!creator.empty()) {
                applyCreatorLabel(byLbl, creator);
            } else if (loadThumb && entry->levelID > 0) {
                fetchCreatorAsync(entry->levelID, byLbl);
            }

            std::string badgeTxt = entry->twoPlayer
                ? fmt::format("#{} [2P]", entry->position)
                : fmt::format("#{}", entry->position);

            float badgeW = entry->twoPlayer ? 56.f : 40.f;

            auto* badgeBg = NineSlice::create("square02b_001.png");
            badgeBg->setContentSize({badgeW * 2.f, 13.f * 2.f});
            badgeBg->setScale(0.5f);
            badgeBg->setColor(rankBadgeColor(entry->position));
            badgeBg->setOpacity(235);
            badgeBg->setPosition({CARD_WIDTH / 2.f, 12.f});
            card->addChild(badgeBg, 3);

            auto* sub = CCLabelBMFont::create(badgeTxt.c_str(), "bigFont.fnt");
            sub->setPosition({CARD_WIDTH / 2.f, 12.f});
            sub->limitLabelWidth(badgeW - 8.f, 0.26f, 0.14f);
            card->addChild(sub, 4);
        } else {
            auto* sub = CCLabelBMFont::create("Ready", "goldFont.fnt");
            sub->setPosition({CARD_WIDTH / 2.f, 16.f});
            sub->setScale(0.45f);
            card->addChild(sub, 3);
        }

        auto* border = NineSlice::create("GJ_square07.png");
        border->setContentSize({CARD_WIDTH, CARD_HEIGHT});
        border->setPosition({CARD_WIDTH / 2.f, CARD_HEIGHT / 2.f});
        border->setColor(highlight ? ccColor3B{255, 215, 85} : ccColor3B{95, 115, 160});
        border->setOpacity(highlight ? 235 : 140);
        card->addChild(border, 5);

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
        auto* card = makeCard(cardEntry, i == 0 && target.has_value(), true);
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
        bool loadThumb = (i >= 26); // only the winner and close 'neighbor' cards
        auto* card = makeCard(cards[i], isWinner, loadThumb);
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