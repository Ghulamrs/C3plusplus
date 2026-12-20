#include <cstdio>
#include <string>
#include <vector>

struct Base { std::string name; };
struct Item : Base { std::string &ref; std::string *ptr; std::string arr[2]; int n; static std::string shared; Item() : ref(name), ptr(&name), n(0) {} Item(const Item &o) : Base(o), ref(name), ptr(&name), n(o.n) { arr[0] = o.arr[0]; arr[1] = o.arr[1]; } };
std::string Item::shared = "b";
struct Num { double d; operator double() const { return d; } };
struct Both { Num num; int n; };

template <class T> struct Index {
    int inherited(const std::vector<T> &v) const {
        const std::string want(1, 'b');
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) if (v[i].name != want) k += v[i].n;
        return k;
    }
    int reference(const std::vector<T> &v) const {
        const std::string want(1, 'b');
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) { if (v[i].ref != want) k += v[i].n; if (*v[i].ptr == want) k += 10; }
        return k;
    }
    int array(const std::vector<T> &v) const {
        const std::string want(1, 'b');
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) { if (v[i].arr[1] != want) k += v[i].n; if (v[i].shared == want) k += 100; }
        return k;
    }
    int scalar(const std::vector<T> &v) const {
        const std::string want("b");
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) { if (v[i].n != static_cast<int>(want.size())) k += v[i].n; if (v[i].name.size() != want.size()) k += 50; }
        return k;
    }
};
template <class T> double conv(const std::vector<T> &v) {
    double k = 0;
    for (std::size_t i = 0; i < v.size(); ++i) { k += v[i].num + 1; k += v[i].num * v[i].n; if (v[i].num < 2.0) k += 100; }
    return k;
}

int main() {
    std::vector<Item> v(4);
    v[0].name = "a"; v[1].name = "b"; v[2].name = "cc"; v[3].name = "b";
    for (std::size_t i = 0; i < v.size(); ++i) { v[i].n = static_cast<int>(i) + 1; v[i].arr[1] = i % 2 ? "b" : "z"; }
    Index<Item> x;
    std::vector<Both> w(3);
    for (int i = 0; i < 3; ++i) { w[i].num.d = i + 0.5; w[i].n = i + 2; }
    std::printf("%d %d %d %d %.2f\n", x.inherited(v), x.reference(v), x.array(v), x.scalar(v), conv(w));
    return 0;
}
