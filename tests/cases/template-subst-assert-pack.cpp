// cx-m87am: a static_assert over a pack's length is asserted under the binding, at a function's door and a member template's.
extern "C" int printf(const char *, ...);
template <class... A> int few(A...) { static_assert(sizeof...(A) < 3, "few"); return sizeof...(A); }
struct Made {
    int n;
    template <class F, class... A> explicit Made(F f, A...) : n(f) { static_assert(sizeof...(A) == 0, "alone"); }
    template <class... A> int count(A...) { static_assert(sizeof...(A) >= 1, "some"); const int k = sizeof...(A); return k * 10 + n; }
};
int main() {
    Made m(4), c('a');
    printf("%d %d %d\n", few(), few(1), few(1, 'a'));
    printf("%d %d %d %d\n", m.n, c.n, m.count(1), m.count('a', 2.5));
    return 0;
}
