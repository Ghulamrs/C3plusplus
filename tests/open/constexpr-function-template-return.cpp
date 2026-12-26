// cx-m87cb: `constexpr T` in a function template: constexpr of a function adds no const to what it returns ([dcl.constexpr]).
// cxx3 refuses the specialization as declared twice; under -templates=subst it compiles and is named _Z7squaredIiEKT_S0_.
extern "C" int printf(const char *, ...);
template <class T> constexpr T squared(T v) { return v * v; }
int main() {
    printf("%d %d\n", squared<int>(9), squared(4));
    return 0;
}
