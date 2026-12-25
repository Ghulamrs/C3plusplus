// `(Row<T>::n)`, a member named through its own class template in parentheses: clang reads an expression, cxx3 a type it then refuses.
extern "C" int printf(const char *, ...);
template <class T> struct Row {
    T n;
    T *count() { return &(Row<T>::n); }
};
int main() {
    Row<int> r;
    r.n = 3;
    printf("%d\n", *r.count());
    return 0;
}
