// `t == 3` over an `enum class` is ill-formed in a `sizeof` too, [dcl.enum]/10: nothing is measured, in either mode.
enum class E { a = 3, b = 5 };

template <class T> int k(T t) { return (int)sizeof(t == 3); }

int main() {
    return k(1) + k(E::a);
}
