// cx-m87cd: a constexpr pointer is itself const and what it points at is not ([dcl.constexpr]/9): cxx3 has `const int *const`.
int held = 1;
constexpr int *place = &held;
int main() {
    *place = 4;
    return held == 4 ? 0 : 1;
}
