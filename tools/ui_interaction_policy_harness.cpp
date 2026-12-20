#include "ui_interaction_policy.h"

#include <cassert>

using ui_interaction_policy::SwipeAction;

int main() {
    assert(ui_interaction_policy::classify_swipe(350, 240, 220, 245) ==
           SwipeAction::NextCard);
    assert(ui_interaction_policy::classify_swipe(120, 240, 230, 235) ==
           SwipeAction::PreviousCard);
    assert(ui_interaction_policy::classify_swipe(240, 180, 242, 310) ==
           SwipeAction::OpenMenu);
    assert(ui_interaction_policy::classify_swipe(240, 320, 242, 190) ==
           SwipeAction::NextDeck);
    assert(ui_interaction_policy::is_tap(120, 4, -3));
    assert(!ui_interaction_policy::is_tap(120, 70, 0));
    return 0;
}
