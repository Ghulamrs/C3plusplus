// `T(k), h(6);` is a declaration of two, so k is declared twice in one block.
struct T { int v; T(int k = 0) : v(k) {} };
int main() {
    int k = 5;
    T(k), h(6);
    return h.v;
}
