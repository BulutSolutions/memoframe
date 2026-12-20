#pragma once

#include <stdint.h>
#include <stdlib.h>

namespace ui_interaction_policy {

constexpr int16_t kHorizontalSwipePx = 60;
constexpr int16_t kVerticalSwipePx = 70;
constexpr int16_t kTopEdgePx = 56;
constexpr uint32_t kTapMaxMs = 450;

enum class SwipeAction : uint8_t {
    None = 0,
    NextCard,
    PreviousCard,
    NextDeck,
    OpenMenu,
};

inline SwipeAction classify_swipe(int16_t start_x, int16_t start_y,
                                  int16_t end_x, int16_t end_y) {
    const int16_t dx = end_x - start_x;
    const int16_t dy = end_y - start_y;
    const int16_t abs_dx = static_cast<int16_t>(abs(dx));
    const int16_t abs_dy = static_cast<int16_t>(abs(dy));

    if (abs_dx > kHorizontalSwipePx && abs_dx > (abs_dy * 3 / 2)) {
        return dx < 0 ? SwipeAction::NextCard : SwipeAction::PreviousCard;
    }
    if (abs_dy > kVerticalSwipePx && abs_dy > (abs_dx * 3 / 2)) {
        return dy > 0 ? SwipeAction::OpenMenu : SwipeAction::NextDeck;
    }
    return SwipeAction::None;
}

inline bool is_tap(uint32_t duration_ms, int16_t dx, int16_t dy) {
    return duration_ms < kTapMaxMs && abs(dx) < 30 && abs(dy) < 30;
}

}  // namespace ui_interaction_policy
