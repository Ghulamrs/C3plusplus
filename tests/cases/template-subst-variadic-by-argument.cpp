// `printf(s, t)` over a dependent argument in a made body: the one function of the name, its tail as the ellipsis takes it.
extern "C" int printf(const char *, ...);

template <class T> void show(const char *what, T t) { printf("%s %d\n", what, t); }
template <class T> void real(T t) { printf("%.1f\n", t); }
template <class T, int N> void both(const T (&a)[N]) { for (int i = 0; i < N; i++) printf("%d ", a[i]); printf("%d\n", N); }

int main() {
    const short a[] = { 1, 2, 3 };
    show("char", 'a');
    show("int", 4);
    real(1.5f);
    both(a);
    return 0;
}
