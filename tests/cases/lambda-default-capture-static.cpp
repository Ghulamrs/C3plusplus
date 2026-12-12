// A capture-default does not capture a variable of static storage: the body names the static itself, so a `[=]`
// lambda reads the static's value when it is called, and a lambda that names only statics captures nothing.
#include <cstdio>

int byValue() {
    static int w = 5;
    auto f = [=]() { return w; };
    w = 9;
    return f();
}
int byReference(int t) {
    static const int words[] = { 3, 4 };
    static int seen = 0;
    auto f = [&](int k) { seen++; return words[k] + t; };
    return f(1) + f(0) + seen;
}
int onlyStatics() {
    static int n = 40;
    auto f = [&]() { return ++n; };
    f();
    return f();
}

int main() {
    std::printf("%d %d %d\n", byValue(), byReference(10), onlyStatics());
    return 0;
}
