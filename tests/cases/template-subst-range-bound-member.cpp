#include <cstdio>
#include <vector>

struct Bag { std::vector<int> vals; };

struct Sum {
    int scale;
    template <class R> int over(const R &r) const;
};

template <class R> int Sum::over(const R &r) const {
    int total = 0;
    for (const int &x : r.vals) total += x * scale;
    return total;
}

int main() {
    Bag b;
    b.vals.push_back(2);
    b.vals.push_back(5);
    Sum s;
    s.scale = 3;
    std::printf("%d\n", s.over(b));
    return 0;
}
