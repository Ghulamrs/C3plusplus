#include <cstdio>
#include <vector>
#include <string>
template <class E> struct Flow {
    std::vector<std::string> names; E e;
    std::string join(const std::string &sep) {
        std::string out;
        auto put = [&](const std::string &s) { if (!out.empty()) out += sep; out += s; };
        for (std::size_t i = 0; i < names.size(); i++) put(names[i]);
        return out;
    }
    int thrower(int p) {
        std::vector<int> local(3, p);
        auto risky = [&](int x) { if (x > 2) throw x; return local[x]; };
        int got = 0;
        try { got += risky(1); got += risky(5); } catch (int k) { got += k * 100; }
        return got;
    }
};
template <class T> int freefn(T n) {
    std::vector<T> post(3, n);
    auto pick = [&](int i) { return post[i] * 2; };
    return (int)pick(1);
}
int main() {
    Flow<int> f; f.names.push_back("a"); f.names.push_back("bc");
    Flow<char> g; g.names.push_back("x");
    std::printf("%s %s %d %d %d %d\n", f.join(", ").c_str(), g.join("-").c_str(), f.thrower(4), g.thrower(6), freefn(5), freefn<short>(6));
    return 0;
}
