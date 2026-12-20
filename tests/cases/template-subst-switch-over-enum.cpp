// R5: a switch over no template parameter in a made body - its labels the read's values; a label over a parameter, `case
// sizeof(T):` or `case static_cast<int>(T(3.5)):`, stays the replay's.
#include <cstdio>

enum Op { Add, Sub, Mul, Div, Lt, Eq };

template <class F>
bool arith(Op op, F l, F r, F *out) {
    switch (op) {
    case Add: *out = l + r; return true;
    case Sub: *out = l - r; return true;
    case Mul: *out = l * r; return true;
    case Div: if (r == 0) return false;
              *out = l / r; return true;
    default: return false;
    }
}

template <class F>
bool compare(Op op, F l, F r, long long *out) {
    switch (op) {
    case Lt: *out = l < r; return true;
    case Eq: *out = l == r; return true;
    default: break;
    }
    return false;
}

template <class T>
int sized(int n) {
    switch (n) {
    case sizeof(T): return 1;
    case 100: return 2;
    default: return 0;
    }
}

template <class T>
int converted(int n) {
    switch (n) {
    case static_cast<int>(T(3.5)): return 1;
    default: return 0;
    }
}

int main() {
    double d = 0;
    float f = 0;
    long long c = 0, e = 0;
    const bool a = arith(Div, 7.0, 2.0, &d), b = arith(Mul, 1.5f, 4.0f, &f), z = arith(Div, 1.0, 0.0, &d);
    const bool p = compare(Lt, 1.0f, 2.0f, &c), q = compare(Eq, 3.0, 3.0, &e), r = compare(Add, 1.0, 1.0, &e);
    std::printf("%d %g %d %g %d\n", a, d, b, f, z);
    std::printf("%d %lld %d %lld %d\n", p, c, q, e, r);
    std::printf("%d %d %d %d %d\n", sized<int>(4), sized<char>(100), sized<double>(3), converted<double>(3), converted<int>(4));
    return 0;
}
