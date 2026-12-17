#include <cstdio>

struct Id { unsigned v; };

struct Walker {
    int weights[3];
    template <class Visit> void each(Visit visit) const {
        for (unsigned k = 0; k < 3; k++) {
            const Id id = {k};
            visit(id, weights[k]);
        }
    }
};

int main() {
    Walker w = {{2, 3, 5}};
    int total = 0;
    w.each([&](Id id, int weight) { total += static_cast<int>(id.v) * weight; });
    w.each([&](Id, int weight) { total += weight; });
    std::printf("%d\n", total);
    return 0;
}
