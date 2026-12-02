// R5-m step 6: pair's `second(static_cast<T2 &&>(b))` where T2 is itself a pair - its converting constructor template is
// ranked beside the implicit move, and the replay reads that template's declaration in a frame of its own, putting the outer
// one back (C6xPipe.cpp's key, the shape step 5 failed -check on). Under -check=templates the frames are still held equal.
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

typedef std::pair<std::pair<int, std::string>, std::vector<int> > Tail;
typedef std::pair<std::pair<int, long>, Tail> Key;

int main() {
    std::vector<int> args;
    args.push_back(3);
    args.push_back(4);
    const std::string text = "add";
    std::map<Key, int> made;
    for (int i = 0; i < 3; i++) {
        const Key key(std::make_pair(i % 2, 10L), std::make_pair(std::make_pair(7, text), args));
        made[key] += i + 1;
    }
    for (std::map<Key, int>::const_iterator it = made.begin(); it != made.end(); ++it)
        printf("%d %ld %d %s %d %d -> %d\n", it->first.first.first, it->first.first.second, it->first.second.first.first,
               it->first.second.first.second.c_str(), static_cast<int>(it->first.second.second.size()), it->first.second.second[1], it->second);
    return 0;
}
