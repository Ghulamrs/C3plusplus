// A made constructor marks the destructors its pads call as used, as the replay's do, even where the read laid the pad itself:
// a class member's or base's implicit destructor is then defined in the same pass, and emitted in the same order.
#include <stdio.h>
#include <string>
struct Named { std::string n; Named() : n("x") {} };
template <class T> struct Holder {
    Named nm;
    T v;
    Holder(T x) : v(x) {}
};
struct Tagged { std::string t; Tagged() : t("y") {} };
template <class T> struct Over : Tagged {
    Named nm;
    Over(T) {}
};
int main() {
    Holder<long> h(9);
    Over<int> o(1);
    printf("%ld %s %s %s\n", h.v, h.nm.n.c_str(), o.t.c_str(), o.nm.n.c_str());
    return 0;
}
