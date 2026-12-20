#include <cstdio>
struct Num { double v; operator long long() const { return (long long)(v * 2); } operator double() const { return v; } operator bool() const { return v != 0; } };
template <class T> struct Conv {
    T t;
    Conv(T x) : t(x) {}
    bool truth() const { return static_cast<bool>(t); }
};
int main() {
    Num n = { 2.75 }; Conv<Num> cn(n);
    std::printf("%d\n", (int)cn.truth());
    return 0;
}
