#pragma once

#include "../manager/RouletteManager.hpp"
#include <Geode/Geode.hpp>
#include <cocos2d.h>

#include <functional>
#include <vector>

class RollingLayer : public cocos2d::CCLayer {
public:
    static RollingLayer* create(cocos2d::CCSize size);

    bool init(cocos2d::CCSize size);

    void showIdleState(const std::optional<DemonEntry>& activeTarget, const std::string& modeName);
    void spinToTarget(const std::vector<DemonEntry>& pool,
                      const DemonEntry& chosen,
                      float duration,
                      std::function<void()> onFinished);

    bool isAnimating() const { return m_animating; }
    void update(float dt) override;

private:
    cocos2d::CCSize m_size;
    cocos2d::CCClippingNode* m_clipper = nullptr;
    cocos2d::CCNode* m_container = nullptr;

    std::vector<DemonEntry> m_items;

    bool m_animating = false;
    bool m_hasLandedReel = false;
    int m_landedTargetID = 0;
    float m_elapsed = 0.0f;
    float m_duration = 2.6f;
    float m_startX = 0.0f;
    float m_targetX = 0.0f;
    int m_lastCardIndex = -1;

    std::function<void()> m_onFinished;

    static constexpr float CARD_WIDTH = 136.0f;
    static constexpr float CARD_HEIGHT = 60.0f;
    static constexpr float CARD_PADDING = 10.0f;
    static constexpr float STRIDE = CARD_WIDTH + CARD_PADDING;

    void setReelItems(const std::vector<DemonEntry>& items, size_t centerIndex);
    cocos2d::CCNode* createCardNode(const DemonEntry& entry, bool placeholder = false);
    void playTickSFX();
    void playLandSFX();
};
