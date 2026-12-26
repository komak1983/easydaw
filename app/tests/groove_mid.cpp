// The same checks with the unit's jobs, 256 frames (groove_long: 512, what a track ahead computes at once):
// python3 -B <sdk>/tools/host_test.py app groove_mid
#define GROOVE_TEST_BLOCK kJobFrames
#include "groove.cpp"
