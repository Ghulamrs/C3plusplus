// R5-h: a cast to a pointer in a template's body, every form that names one - C-style, functional through a typedef,
// static_cast, const_cast and reinterpret_cast - and `(void)p`, `(bool)p`, `(int)e` made under -templates=subst as the replay converts them.
extern "C" int printf(const char *, ...);

template <class T> const unsigned char *bytes(const T *p) { return (const unsigned char *)p; }
template <class T> T *fromVoid(void *v) { return static_cast<T *>(v); }
template <class T> void *toVoid(T *p) { return static_cast<void *>(p); }
template <class T> T *unconst(const T *p) { return const_cast<T *>(p); }
template <class T> char *raw(T *p) { return reinterpret_cast<char *>(p); }
template <class T> T *same(T *p) { typedef T *Ptr; return Ptr(p); }
enum Colour { red, green = 5 };
template <class T> int flag(T *p, Colour c) { (void)p; return (int)(bool)p + (int)c + static_cast<int>(c); }
template <class T> long long diff(T *a, T *b) { return reinterpret_cast<char *>(b) - (char *)a; }

int main() {
    int a[2] = { 0x01020304, 7 };
    double d = 2.5;
    printf("%d\n", bytes(&a[0])[0] + bytes(&a[0])[3]);
    printf("%d %g\n", *fromVoid<int>(&a[1]), *fromVoid<double>(&d));
    printf("%d\n", toVoid(&a[0]) == (void *)a);
    *unconst(&a[1]) = 9;
    printf("%d %d\n", a[1], (int)(raw(&a[1]) - raw(&a[0])));
    printf("%d %d\n", *same(&a[1]), (int)diff(&a[0], &a[1]));
    printf("%d %d\n", flag(&d, green), flag((int *)0, red));
    return 0;
}
