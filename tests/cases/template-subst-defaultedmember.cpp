#include <cstdio>

template <class C>
struct Text {
    const C *s;
    unsigned n;
    unsigned at(C c, unsigned from = 0) const {
        for (unsigned i = from; i < n; i++) if (s[i] == c) return i;
        return n;
    }
    unsigned at(const C *w, unsigned from, unsigned k) const {
        for (unsigned i = from; i + k <= n; i++) {
            unsigned j = 0;
            while (j < k && s[i + j] == w[j]) j++;
            if (j == k) return i;
        }
        return n;
    }
    unsigned at(const C *w, unsigned from = 0) const {
        unsigned k = 0;
        while (w[k] != 0) k++;
        return at(w, from, k);
    }
};

int main() {
    Text<char> t = { "hello world", 11 };
    std::printf("%u %u %u %u\n", t.at("wor"), t.at("o", 5), t.at('l', 4), t.at("zz"));
}
