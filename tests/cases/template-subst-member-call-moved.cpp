// A bound class's member called over `std::move(v)` of a class: the `T &&` overload, as the replay ranks it.
#include <cstdio>
#include <map>
#include <string>
#include <utility>

struct Tag {
    int n;
    explicit Tag(int v) : n(v) {}
};

template <class T> struct Sink {
    int got;
    Sink() : got(0) {}
    void put(const T &v) { got += v.n; }
    void put(T &&v) { got += 100 * v.n; }
};

template <class T> struct Feed {
    Sink<T> sink;
    void give(T &&v) { sink.put(std::move(v)); }
    void lend(const T &v) { sink.put(v); }
};

int main() {
    Feed<Tag> f;
    f.give(Tag(2));
    f.lend(Tag(3));
    std::map<std::string, Tag> m;
    m.emplace(std::string("k"), Tag(4));
    std::pair<const std::string, Tag> p("j", Tag(5));
    m.insert(std::move(p));
    std::printf("%d %d %d %d\n", f.sink.got, (int)m.size(), m.at("k").n, m.at("j").n);
    return 0;
}
