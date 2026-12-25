// A private operator delete[] named by a delete-expression outside the class: clang refuses ([class.access]); cxx3 accepts.
#include <cstddef>
class A {
    void operator delete[](void *) {}

public:
    int v;
};

int main() {
    A *p = 0;
    delete[] p;
    return 0;
}
