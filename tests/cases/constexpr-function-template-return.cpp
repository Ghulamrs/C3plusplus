// cx-m87cd: `constexpr` on a function adds no const to what it returns ([dcl.constexpr]): not to `T`, nor under the `*` or `&` of an
// `int *` or an `int &` - a function, a template, a member, a static member, a member template, a friend. A const written stays.
extern "C" int printf(const char *, ...);

template <class T> constexpr T squared(T v) { return v * v; }
template <class T> constexpr T halved(T v);
template <class T> constexpr T halved(T v) { return v / 2; }
template <class T> constexpr const T kept(T v) { return v + 1; }
template <class T> constexpr T const after(T v) { return v + 2; }
template <class T> constexpr T *same(T *p) { return p; }
template <class T> constexpr T &itself(T &r) { return r; }
template <class T> constexpr const T *readOnly(const T *p) { return p; }
template <class T> constexpr T *const *twice(T *const *p) { return p; }
template <class T> constexpr auto trailing(T v) -> T { return v - 1; }
template <class T, int N> constexpr T &at(T (&a)[N], int i) { return a[i]; }
template <class T> inline constexpr T both(T v) { return v * 3; }
template <class T> constexpr int T::*chosen(int T::*m) { return m; }

constexpr int plain(int v) { return v + 4; }
constexpr int *pointed(int *p) { return p; }
constexpr int &referred(int &r) { return r; }
constexpr const int &looked(const int &r) { return r; }
typedef int *Pointer;
constexpr Pointer named(Pointer p) { return p; }
typedef int (*Unary)(int);
int tripled(int v) { return v * 3; }
constexpr Unary function(Unary f) { return f; }
constexpr int (*spelled(int (*f)(int)))(int) { return f; }

struct Pair { int a, b; };
template <class T> struct Box {
    T held;
    explicit constexpr Box(T v) : held(v) {}
    constexpr T get() const { return held; }
    constexpr const T *look() const { return &held; }
    static constexpr T *through(T *p) { return p; }
    static constexpr T zero() { return T(); }
    template <class U> constexpr U as() const { return static_cast<U>(held); }
    template <class U> static constexpr U &passed(U &u) { return u; }
    friend constexpr T taken(const Box &b) { return b.held; }
};
struct Tool {
    static constexpr int *id(int *p) { return p; }
    template <class T> static constexpr T *of(T *p) { return p; }
};

int main() {
    printf("%d %d\n", squared<int>(9), squared(4));
    printf("%d %d %d %d\n", halved<int>(9), halved(8), kept(1), after<int>(1));
    int n = 5, m = 6;
    *same(&n) = 7;
    itself(m) = 8;
    printf("%d %d %d\n", n, m, *readOnly<int>(&n));
    int *const p = &n;
    **twice(&p) = 9;
    printf("%d %d %d\n", n, trailing(5), both<int>(5));
    int row[3] = { 1, 2, 3 };
    at(row, 1) = 20;
    printf("%d %d %d\n", row[0], row[1], row[2]);
    Pair q = { 1, 2 };
    q.*chosen<Pair>(&Pair::b) = 12;
    printf("%d %d\n", q.a, q.b);
    *pointed(&n) = 30, referred(m) = 31;
    printf("%d %d %d %d\n", plain(1), n, m, looked(m));
    *named(&n) = 32;
    printf("%d %d %d\n", n, function(tripled)(5), spelled(tripled)(6));
    constexpr Box<int> b(41);
    static_assert(b.get() == 41 && plain(3) == 7 && Box<int>::zero() == 0 && b.as<char>() == 41, "folded");
    *Box<int>::through(&n) = 42;
    Box<int>::passed(m) = 43;
    printf("%d %d %d %d %d %d\n", b.get(), *b.look(), n, m, taken(b), b.as<int>());
    *Tool::id(&n) = 44, *Tool::of(&m) = 45;
    printf("%d %d %d\n", n, m, static_cast<int>(sizeof(b.as<char>())));
    int cells[plain(0)] = { 1, 2, 3, 4 };
    printf("%d %d\n", static_cast<int>(sizeof(cells) / sizeof(cells[0])), cells[3]);
    return 0;
}
