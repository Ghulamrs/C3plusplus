template <class T> class A { protected: void operator delete[](void *) {} public: T v; };
template <class T> void drop(T *p) { delete[] p; }
int main() { A<int> *p = 0; drop(p); return 0; }
