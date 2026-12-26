// cx-m87cd: `constexpr explicit`, in that order, on a constructor: the specifiers of a declaration come in any order ([dcl.spec]).
struct Box {
    int held;
    constexpr explicit Box(int v) : held(v) {}
};
int main() {
    constexpr Box b(4);
    return b.held == 4 ? 0 : 1;
}
