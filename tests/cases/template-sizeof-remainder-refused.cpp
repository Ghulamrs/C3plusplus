// `%` takes integers, [expr.mul]/2: `sizeof(t % u)` over a double is ill-formed, though it would measure the same as `t * u`.
template <class T> int k(T t, T u) { return (int)sizeof(t % u); }

int main() {
    return k(1, 2) + k(1.5, 2.5);
}
