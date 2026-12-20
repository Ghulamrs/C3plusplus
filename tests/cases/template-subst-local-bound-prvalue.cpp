// A class local over the parameters whose constructor, chosen under the binding, binds a literal by reference:
// the temporary's slot follows the local's in the frame made from the read, as the replay lays it.
#include <cstdio>
#include <vector>

template <class E> int tally(E n) {
    std::vector<E> post(n, -1);
    std::vector<E> next(n, 2);
    int sum = 0;
    for (int i = 0; i < n; i++) sum += post[i] + next[i];
    return sum;
}

int main() {
    std::printf("%d %d\n", tally(5), tally<short>(7));
    return 0;
}
