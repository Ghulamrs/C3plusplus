#include <cstdio>
#include <vector>
struct Elem { int first; };
struct Rec { std::vector<Elem> elems; Elem raw[2]; int tail; };
int main() {
    Rec r; r.tail = 1; r.raw[1].first = 2;
    std::printf("%d %d\n", r.tail, r.raw[1].first);
    return 0;
}
