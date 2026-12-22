// A static-storage bool from an integer constant holds the integer's byte: 3 where [conv.bool] gives true (cx-m87e, 2026-12-23).
extern "C" int printf(const char *, ...);
bool g = 3;
int main() { printf("%d\n", g); return 0; }
