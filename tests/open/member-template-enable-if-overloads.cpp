// [temp.deduct]/8 on member templates: two overloads whose return types are enable_if's opposite halves. The half a call does not take
// is refused ("'enable_if<0,int>' has no member type called 'type'") where a free function template's is dropped.
#include <cstdio>
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
struct Reader {
    int base;
    template <class U> typename enable_if<(sizeof(U) > 2), int>::type read(U v) const { return base + static_cast<int>(v); }
    template <class U> typename enable_if<(sizeof(U) <= 2), int>::type read(U v) const { return base - static_cast<int>(v); }
};
int main() {
    Reader r = { 10 };
    const int wide = r.read(3), narrow = r.read(static_cast<short>(4));
    std::printf("%d %d\n", wide, narrow);
    return 0;
}
