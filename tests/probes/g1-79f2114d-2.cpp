#include <cstdio>
#include <memory>
#include <utility>
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
enum class Op { Add, Mul = 7 };
int main() {
    std::unique_ptr<int> bad = make_owned<int>(Op::Mul);
    std::printf("%d\n", *bad);
    return 0;
}
