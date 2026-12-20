#include <stdio.h>
#include <string>
#include <utility>

template <class It> void swapHeld(It a, It b) {
    auto held = std::move(*a);
    *a = std::move(*b);
    *b = std::move(held);
}

int main() {
    std::string x("left"), y("right");
    swapHeld(&x, &y);
    printf("%s %s\n", x.c_str(), y.c_str());
    return 0;
}
