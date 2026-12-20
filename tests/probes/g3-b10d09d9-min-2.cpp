#include <cstdio>
#include <utility>
int main() {
    typedef std::pair<char, std::pair<long long, short> > K;
    std::pair<const K, int> e(K('c', std::pair<long long, short>(5LL, (short)2)), 8);
    std::pair<K, int> dcopy(e);
    std::printf("%c %lld %d\n", dcopy.first.first, dcopy.first.second.first, dcopy.second);
    return 0;
}
