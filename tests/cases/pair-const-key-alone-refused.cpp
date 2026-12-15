// [pairs.pair]: pair<const K, V> has no constructor from its key alone; a map builds such an element by a tag of its own.
#include <utility>
struct X { int v; };
int main() {
    std::pair<const int, X> p(1);
    return p.first;
}
