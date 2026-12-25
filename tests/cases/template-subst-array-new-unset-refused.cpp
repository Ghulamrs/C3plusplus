// `new T[n]` over a class whose const member nothing sets: its default constructor is deleted ([class.ctor]/5).
struct Fixed { const int v; };
template <class T> T *blank(int n) { return new T[n]; }
int main() { return blank<Fixed>(3) == 0; }
