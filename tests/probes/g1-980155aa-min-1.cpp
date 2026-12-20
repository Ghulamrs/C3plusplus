#include <cstdio>
#include <string>
struct Rec { const char *raw; };
struct Res { std::string str; };
struct Typer {
    template <class R> void conv(const R &r) { held.str = r.raw; }
    Res held;
};
int main() {
    Typer t;
    Rec r = { "raw" };
    t.conv(r);
    std::printf("%s\n", t.held.str.c_str());
    return 0;
}
