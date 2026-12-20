// [ios.base], [facet.num.put.virtuals]: `uppercase` writes hex digits, the x of a base and a float's exponent
// letter in capitals; `showbase` writes 0x or 0 before a nonzero hex or octal value, and nothing before 0.
// cppparse's CvCheck writes `std::hex << std::uppercase` (lane cx-cpprun, 2026-12-20).
#include <iostream>
#include <sstream>

int main() {
    std::ostringstream s;
    s << std::hex << std::uppercase << 255u << "h " << 3054 << ' ' << std::showbase << 255 << ' ' << 0 << ' ';
    s << std::nouppercase << 255 << ' ' << std::oct << 8 << ' ' << std::noshowbase << 8 << ' ' << std::dec << 12;
    s << ' ' << std::uppercase << std::scientific << 1.5e10 << ' ' << std::fixed << 2.5;
    std::cout << s.str() << '\n';
    std::cout << ((std::cout.flags() & std::ios_base::uppercase) != 0) << ' '
              << ((s.flags() & std::ios_base::uppercase) != 0) << '\n';
    return 0;
}
