#pragma once
#include "../manager/RunData.hpp"
#include <Geode/Geode.hpp>
#include <optional>
#include <functional>
#include <vector>

class RollingLayer : public cocos2d::CCLayer {
    cocos2d::CCClippingNode* m_clipper = nullptr;
    cocos2d::CCNode* m_container = nullptr;
    cocos2d::CCNode* m_winnerCard = nullptr;

    bool m_animating = false;
    float m_elapsed = 0.f;
    float m_duration = 3.2f;
    float m_startX = 0.f;
    float m_targetX = 0.f;
    int m_lastTickIdx = -1;
    std::function<void()> m_onDone;

    public:

    static RollingLayer* create(cocos2d::CCSize size);
    void showIdle(
        const std::optional<DemonEntry>& target,
        const std::optional<DemonEntry>& left = std::nullopt,
        const std::optional<DemonEntry>& right = std::nullopt
    );
    void spin(const std::vector<DemonEntry>& cards, std::function<void()> onDone);
    bool isAnimating() const { return m_animating; }

    protected:

    bool init(cocos2d::CCSize size);
    void update(float dt) override;
};