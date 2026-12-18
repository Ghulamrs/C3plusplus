#include <cstdio>
#include <deque>
int main() {
    std::deque<int> d;
    for (int i = 0; i < 5; i++) d.push_back(i * 3);
    d.push_front(7);
    d[2] += 10;
    std::printf("%d %d %d\n", static_cast<int>(d.size()), d[2], d.front() + d.back());
}
