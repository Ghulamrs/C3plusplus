// R5: a 'conditional' whose condition builds a class temporary - `t.find(k) != t.end().link() ? 1 : 0` (map's count).
#include <cstdio>

struct Link { int key; };

template <class K>
struct Iter {
    Link *at;
    Iter(Link *a) : at(a) {}
    Link *link() const { return at; }
    bool operator==(const Iter &o) const { return at == o.at; }
};

template <class K>
struct Tree {
    Link *items;
    int n;
    void add(K k) { items[n].key = (int)k; n++; }
    Link *findLink(const K &k) { for (int i = 0; i < n; i++) if (items[i].key == (int)k) return &items[i]; return items + 4; }
    Iter<K> end() { return Iter<K>(items + 4); }
    Iter<K> find(const K &k) { return Iter<K>(findLink(k)); }
};

template <class K>
struct Set {
    Tree<K> t;
    void put(K k) { t.add(k); }
    int count(const K &k) { return t.findLink(k) != t.end().link() ? 1 : 0; }
    int has(const K &k) { return t.find(k) == t.end() ? 0 : 1; }
};

int main() {
    Link la[4], lb[4];
    Set<int> a;
    a.t.items = la; a.t.n = 0;
    a.put(3); a.put(7);
    std::printf("%d %d %d %d\n", a.count(3), a.count(4), a.has(7), a.has(8));
    Set<char> b;
    b.t.items = lb; b.t.n = 0;
    b.put('x');
    std::printf("%d %d %d %d\n", b.count('x'), b.count('y'), b.has('x'), b.has('z'));
    return 0;
}
