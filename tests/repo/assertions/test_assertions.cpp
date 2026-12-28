#include <cassert>

// Registered to fail. If a release build turns assert() off, this program ends well and its test says so.
int main() {
    assert(false);
    return 0;
}
