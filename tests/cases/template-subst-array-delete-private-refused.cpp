// `delete[] p` over a class whose destructor is private, where no friend asks.
struct Shut { int v; private: ~Shut() {} };
template <class T> void drop(T *p) { delete[] p; }
int main() { Shut *none = 0; drop(none); return 0; }
