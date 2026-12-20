#include <cstdio>
#include <vector>

struct Five {
    int get() const { return 5; }
};

struct Nine {
    int get() const { return 9; }
};

struct Meter {
    int v_;
    template <class T> explicit Meter(T &&t) : v_(t.get()) {}
};

int main() {
    std::vector<Meter> all;
    Five five;
    all.emplace_back(five);
    all.emplace_back(Nine());
    int sum = 0;
    for (std::size_t i = 0; i < all.size(); i++) sum += all[i].v_;
    std::printf("%d %d\n", static_cast<int>(all.size()), sum);
    return 0;
}
