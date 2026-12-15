#include <cstdio>
#include <map>
#include <stdexcept>

template <class T> struct Slots {
    T v[3];
    int n;
    T &at(int i) {
        if (i < 0 || i >= n) throw std::out_of_range("Slots::at");
        return v[i];
    }
    const T &at(int i) const {
        if (i >= n) throw std::range_error("Slots::at const");
        return v[i];
    }
};

int main() {
    Slots<int> s;
    s.n = 2;
    s.v[0] = 4, s.v[1] = 6;
    int r = s.at(0) + s.at(1);
    try {
        s.at(5);
    } catch (const std::out_of_range &e) {
        std::printf("%s ", e.what());
        r += 10;
    }
    const Slots<double> d = { { 1.5, 2.5, 0 }, 1 };
    try {
        d.at(1);
    } catch (const std::runtime_error &e) {
        std::printf("%s ", e.what());
        r += 100;
    }
    std::map<int, int> m;
    m[7] = 3;
    r += m.at(7);
    try {
        m.at(8);
    } catch (const std::exception &e) {
        std::printf("%s ", e.what());
        r += 1000;
    }
    std::printf("%d %.1f\n", r, d.at(0));
}
