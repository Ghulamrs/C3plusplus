#include <cstdio>
#include <cstring>

static void report(const char *n, int w, int f) { std::printf("%s %d %d\n", n, w, f); }

template <class T> struct Box {
    T v;
    const char *name() const { return "box"; }
    int width() const { return static_cast<int>(std::strlen("wide")) + static_cast<int>(sizeof(T)); }
    int first() const {
        char word[] = "kit";
        return word[0] + static_cast<int>(sizeof word);
    }
    void show() const { report(name(), width(), first()); }
};

template <class T> const char *kind(T) { return "plain"; }

int main() {
    Box<int> b;
    b.v = 1;
    b.show();
    Box<char> c;
    c.v = 2;
    c.show();
    std::printf("%s %s\n", kind(3), kind(2.5));
    std::printf("%d\n", std::strcmp(b.name(), c.name()));
}
