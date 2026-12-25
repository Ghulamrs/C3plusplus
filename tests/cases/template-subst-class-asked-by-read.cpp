// A class template-id over no parameter that nothing before the template's body asks for - `Sel<true>::type`, `Sel<int>::twice(k)`,
// the result type of a call of `pass(w)` - is made for the definition's read, which reads the body with its members.
extern "C" int printf(const char *, ...);

template <bool B> struct Flag { typedef int type; static int plus(int k) { return k + 1; } static const int c = 4; };
template <> struct Flag<false> { typedef char type; static int plus(int k) { return k + 2; } };
template <class U> struct Bare { typedef U type; };
template <class U> struct Bare<U &> { typedef U type; };
template <class U> typename Bare<U>::type &&pass(U &&u) { return static_cast<typename Bare<U>::type &&>(u); }
int took(int &&x) { return x * 2; }
int took(const int &x) { return x * 3; }

template <class T> int typed(T k) { Flag<true>::type w = 2; Flag<false>::type c = 'a'; return w + k + (int)sizeof(c); }
template <class T> int called(T k) { return Flag<true>::plus(3) * 10 + Flag<false>::plus(3) + Flag<true>::c + k; }
template <class T> int moved(T k, int w) { return k + took(pass(w)) * 10 + took(w); }
template <class T> struct Held {
    T t;
    int add(T x, int w) { t = x + w; return t; }
    int moved(T x, int w) { return add(x, pass(w)); }
    int sized() const { Bare<double>::type d = 1.5; return (int)(d * 2) + t; }
};

template <class T> void all(T k) {
    Held<T> h;
    h.t = k;
    printf("%d %d %d ", typed(k), called(k), moved(k, 5));
    printf("%d ", h.sized());
    printf("%d\n", h.moved(k, 7));
}

int main() {
    all(1);
    all((short)20);
    return 0;
}
