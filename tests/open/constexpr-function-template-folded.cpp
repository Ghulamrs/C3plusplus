// cx-m87cd: a call of a constexpr function template is a constant expression ([expr.const]); cxx3 folds a function's and a member's.
template <class T> constexpr T squared(T v) { return v * v; }
static_assert(squared<int>(3) == 9, "folded");
int main() {
    int cells[squared(2)] = { 1, 2, 3, 4 };
    return sizeof(cells) / sizeof(cells[0]) == 4 ? 0 : 1;
}
