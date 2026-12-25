class A { void operator delete(void *) {} public: ~A() {} int v; };
int main() { A *p = 0; delete p; return 0; }
