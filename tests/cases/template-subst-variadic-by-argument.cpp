// `printf(s, t)` over a dependent argument in a made body: the one function of the name, its tail as the ellipsis takes it.
extern "C" int printf(const char *, ...);

template <class T> void show(const char *what, T t) { printf("%s %d\n", what, t); }
template <class T> void real(T t) { printf("%.1f\n", t); }

int main() {
    show("char", 'a');
    show("int", 4);
    real(1.5f);
    return 0;
}
