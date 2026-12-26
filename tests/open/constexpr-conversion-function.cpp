// cx-m87cd: a conversion function declared constexpr ([class.conv.fct], [dcl.constexpr]/3), refused as no type.
struct Box {
    int held;
    constexpr operator int() const { return held; }
};
int main() {
    Box b = { 4 };
    return b == 4 ? 0 : 1;
}
