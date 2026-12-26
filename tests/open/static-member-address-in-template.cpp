// The address of a static const member of a class template that is defined outside it, taken in a member's body: clang gives the
// object's address, and the lowering refuses it ("an address of what is not an object").
#include <cstdio>

template <class T>
struct Store {
    static const unsigned npos = static_cast<unsigned>(-1);
    int address(const unsigned &end = npos) { return &end == &npos ? 1 : 0; }
};
template <class T> const unsigned Store<T>::npos;

int main() {
    Store<int> s;
    std::printf("%d\n", s.address());
    return 0;
}
