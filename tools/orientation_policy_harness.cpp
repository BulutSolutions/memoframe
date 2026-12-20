#include <assert.h>
#include "../src/orientation_policy.h"

int main() {
    ScreenOrientation orientation = ORIENT_0;
    assert(orientation_policy::classify(0.95f, 0.02f, orientation));
    assert(orientation == ORIENT_0);
    assert(orientation_policy::classify(-0.95f, 0.02f, orientation));
    assert(orientation == ORIENT_180);
    assert(orientation_policy::classify(0.02f, -0.95f, orientation));
    assert(orientation == ORIENT_90);
    assert(orientation_policy::classify(0.02f, 0.95f, orientation));
    assert(orientation == ORIENT_270);
    assert(!orientation_policy::classify(0.70f, 0.65f, orientation));

    int16_t x = 0;
    int16_t y = 0;
    orientation_policy::transform_touch(ORIENT_0, 10, 20, x, y);
    assert(x == 10 && y == 20);
    orientation_policy::transform_touch(ORIENT_90, 10, 20, x, y);
    assert(x == 20 && y == 469);
    orientation_policy::transform_touch(ORIENT_180, 10, 20, x, y);
    assert(x == 469 && y == 459);
    orientation_policy::transform_touch(ORIENT_270, 10, 20, x, y);
    assert(x == 459 && y == 10);
    return 0;
}
