#pragma once

// **`--health`** (M8.8, doc-cxx3/M8-PLAN-health.md): cppparse's body rules (W150-W157, W147) run over the tree Sema
// types, after the parser accepted the unit; codes and wording are cppparse's, so its report is the oracle row by row.

#include "../syntax/Syntax.h"

#include <cstddef>
#include <string>
#include <vector>

class Source;

namespace sema {

struct HealthFinding {
    int severity;           // 0 error, 1 warning, 2 info: cppparse's order
    std::string code, file, message;
    int line;
};

// A function at namespace scope as one unit wrote it, for the project rules asked over every unit (W133).
struct HealthFunction {
    std::string name, params, file;     // the name as written, its parameters as the parser describes them
    std::size_t arity;
    int line;
    bool defined;
    bool refused;           // read from a unit the compiler refused in part: a definition whose body was refused has none
};

// The unit's live functions' findings and an E100 per "file:line:name" noted missing, in cppparse's order.
std::vector<HealthFinding> healthChecks(const syntax::Tree &tree, const Source &src, const std::vector<std::string> &missing);
// The unit's namespace-scope functions, declared or defined, appended to `out`.
void healthFunctions(const syntax::Tree &tree, const Source &src, std::vector<HealthFunction> &out);
// The project rules over every unit's functions: W133, a declaration no unit defines.
std::vector<HealthFinding> healthProject(const std::vector<HealthFunction> &functions);
// cppparse's text report (renderHealthText) of the units named `inputs`, as one project: a row two units share, once.
std::string healthReport(const std::vector<std::string> &inputs, std::vector<HealthFinding> findings);

}   // namespace sema
