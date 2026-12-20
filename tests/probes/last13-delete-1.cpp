#include <cstdio>
#include <cstdlib>
#include <new>
static int gone, freed;
struct Body {
    int k;
    Body(int x) : k(x) {}
    ~Body() { gone++; }
    static void operator delete(void *p) { freed++; std::free(p); }
    static void *operator new(std::size_t n) { return std::malloc(n); }
};
struct Arr { ~Arr() { gone += 10; } };
template <class T> struct Owner {
    Body *b_; const Body *cb_; Arr *arr_; T tag_;
    Owner(T tag) : b_(new Body(1)), cb_(new Body(2)), arr_(new Arr[3]), tag_(tag) {}
    T drop() { delete b_; delete cb_; delete[] arr_; Body *n = 0; delete n; return tag_; }
};
int main() {
    Owner<int> a(1); Owner<char> c(2);
    int v = a.drop() + c.drop();
    std::printf("%d %d %d\n", v, gone, freed);
    return 0;
}
