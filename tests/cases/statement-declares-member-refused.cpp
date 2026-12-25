// `Sel<1>::type(z);` declares z, so a z nobody made is no operand of the statement after its block.
template <int N> struct Sel { typedef int type; };
int main() {
    { Sel<1>::type(z); z = 1; }
    return z;
}
