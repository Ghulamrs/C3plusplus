// R5: vector's range insert over pointers - `vector<T> keep(first, last)` built by its constructor template, and
// `insert(at, (const T *)p, (const T *)q)`, a cast's prvalue passed where a function template may answer
#include <vector>
#include <string>
#include <cstdio>
int main() {
    std::vector<unsigned char> b(2, 1);
    std::string s("AB");
    b.insert(b.begin() + 1, s.begin(), s.end());
    std::vector<long> v(1, 5);
    long a[] = { 7, 9 };
    v.insert(v.end(), a, a + 2);
    for (unsigned i = 0; i < b.size(); i++) std::printf("%d ", b[i]);
    for (unsigned i = 0; i < v.size(); i++) std::printf("%ld ", v[i]);
    std::printf("\n");
    return 0;
}
