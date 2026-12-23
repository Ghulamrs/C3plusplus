// Every candidate of a call dropped by its trial, judged from the read under -templates=subst: `t.size()` of a pointer, a sum
// of two pointers and `enable_if<(sizeof(T) & 4) != 0>` at a size of 8 - the call names no function and is refused.
extern "C" int printf(const char *, ...);
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> auto pick(T t) -> decltype(t.size()) { return t.size(); }
template <class T> decltype(T() + T()) pick(T t) { return t; }
template <class T> typename enable_if<(sizeof(T) & 4) != 0 && sizeof(T) != 4, int>::type pick(T) { return 1; }
template <class T> typename enable_if<false, T>::type pick(T) { return 1; }
int main() {
    int i = 0;
    printf("%d\n", pick(&i));
    return 0;
}
