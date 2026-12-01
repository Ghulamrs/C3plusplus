// A string literal passed to `const T &` of T = const char *: the array decays to a pointer, and the reference binds a
// temporary holding it ([dcl.init.ref]/5) - in a class template's member, a function template's and a plain function's.
extern "C" int printf(const char *, ...);

template <class T> struct Stack {
    T items[4];
    int n;
    Stack();
    void push(const T &v) { items[n] = v; n = n + 1; }
};
template <class T> Stack<T>::Stack() : n(0) {}

template <class T> int lengthOf(const T &s) { int k = 0; while (s[k] != 0) k = k + 1; return k; }
int firstChar(const char *const &p) { return p[0]; }

int main() {
    Stack<const char *> s;
    s.push("hi");
    s.push("there");
    const char *const &r = "ref";
    printf("%s %s %d %s %d %d\n", s.items[0], s.items[1], s.n, r, firstChar("A"), lengthOf<const char *>("four"));
    return 0;
}
