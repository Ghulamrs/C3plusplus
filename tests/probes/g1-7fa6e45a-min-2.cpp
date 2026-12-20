#include <cstdio>
struct Sink {
    int which;
    void add(const int &x) { which = 1; }
    void add(int &&x) { which = 2; }
};
int main() {
    Sink s;
    int size = 3;
    s.add(size + 1); std::printf("%d", s.which);
    s.add(static_cast<int>(size)); std::printf("%d", s.which);
    s.add('a'); std::printf("%d", s.which);
    s.add(2.9); std::printf("%d", s.which);
    s.add(size); std::printf("%d\n", s.which);
    return 0;
}
