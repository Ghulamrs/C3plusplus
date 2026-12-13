// [expr]/4, [expr.const]/2: a signed result outside its type is no constant expression.
constexpr int big = 2147483647 + 1;
int main() { return big; }
