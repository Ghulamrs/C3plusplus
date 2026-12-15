#pragma once

// **`--health`** (M8.8, doc-cxx3/M8-PLAN-health.md): cppparse's body rules (W150-W157, W147) run over the tree Sema
// types, after the parser accepted the unit; codes and wording are cppparse's, so its report is the oracle row by row.

#include "../syntax/Syntax.h"

#include <string>
#include <vector>

class Source;

namespace sema {

struct HealthFinding {
    int severity;           // 0 error, 1 warning, 2 info: cppparse's order
    std::string code, file, message;
    int line;
};

// The unit's live functions' findings and an E100 per "file:line:name" noted missing, in cppparse's order.
std::vector<HealthFinding> healthChecks(const syntax::Tree &tree, const Source &src, const std::vector<std::string> &missing);
// cppparse's text report (renderHealthText) of one unit named `input`.
std::string healthReport(const std::string &input, const std::vector<HealthFinding> &findings);

}   // namespace sema
