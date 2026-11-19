#pragma once

#include "../manager/RunData.hpp"
#include <Geode/Geode.hpp>
#include <cocos2d.h>

#include <functional>
#include <optional>
#include <vector>

class RollingLayer : public cocos2d::CCLayer {
public:
    static RollingLayer* create(cocos2d::CCSize size);

    bool init(cocos2d::CCSize size);
    void showIdle(const std::optional<DemonEntry>& activeTarget, const std::string& modeName);
    void spin(const DemonEntry& chosen,
              float duration,
              std::function<void()> onDone);

    bool isAnimating() const { return m_animating; }
    void update(float dt) override;

private:
    cocos2d::CCSize m_size;
    cocos2d::CCClippingNode* m_clipper = nullptr;
    cocos2d::CCNode* m_container = nullptr;

    bool m_animating = false;
    bool m_landed = false;
    int m_landedID = 0;
    float m_elapsed = 0.0f;
    float m_duration = 2.6f;
    float m_startX = 0.0f;
    float m_targetX = 0.0f;
    int m_lastCardIndex = -1;
    std::function<void()> m_onDone;

    static constexpr float CARD_WIDTH = 136.0f;
    static constexpr float CARD_HEIGHT = 60.0f;
    static constexpr float CARD_PADDING = 10.0f;
    static constexpr float STRIDE = CARD_WIDTH + CARD_PADDING;

    void buildReel(const std::vector<DemonEntry>& items, size_t centerIndex);
    cocos2d::CCNode* makeCard(const DemonEntry& entry, bool placeholder = false);
    void playTickSfx();
    void playLandSfx();
};
