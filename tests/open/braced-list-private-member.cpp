// [dcl.init.aggr]/1: a class with a private member is no aggregate, so the braces look for a constructor and find none.
class From { int v; public: int get() const { return v; } };
int main() { From f = { 1 }; return f.get(); }
