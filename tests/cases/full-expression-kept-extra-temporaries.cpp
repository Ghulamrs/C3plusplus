// A full expression kept to its scope that builds more than the object it keeps: a range-based for over a call whose
// argument is a temporary, and a reference bound to a nested class conditional. The argument and the arms' own
// temporaries die at the full expression's end, the kept object at the scope's - also when the loop's body throws.
#include <cstdio>
#include <vector>

static int alive = 0;
struct T {
    int v;
    T(int x) : v(x) { alive++; }
    T(const T &o) : v(o.v) { alive++; }
    ~T() { alive--; std::printf("~T%d ", v); }
};
struct L {
    std::vector<int> xs;
    L(const T &t) { xs.push_back(t.v); xs.push_back(t.v + 1); std::printf("L "); }
    ~L() { std::printf("~L "); }
    const int *begin() const { return xs.data(); }
    const int *end() const { return xs.data() + xs.size(); }
};
L make(const T &t) { return L(t); }

int main(int argc, char **) {
    int k = 0;
    for (int x : make(T(3))) { std::printf("[%d] ", x); k += x; }
    std::printf("| ");
    {
        T keep(1);
        const T &r = argc > 5 ? keep : (argc > 0 ? T(T(7).v + 1) : T(9));
        std::printf("r%d alive%d | ", r.v, alive);
    }
    for (int round = 0; round < 2; round++) {
        try {
            for (int x : make(T(10 * round))) { std::printf("[%d] ", x); if (x % 10 == 1) throw x; }
        } catch (int e) { std::printf("caught%d ", e); }
    }
    std::printf("| %d %d\n", k, alive);
    return 0;
}
