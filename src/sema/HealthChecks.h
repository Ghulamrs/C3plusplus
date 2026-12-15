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
    std::string detail;     // cppparse's second line under a row, empty where its rule gives none
};

// A function at namespace scope as one unit wrote it, for the project rules asked over every unit (W133).
struct HealthFunction {
    std::string name, params, file;     // the name as written, its parameters as the parser describes them
    std::size_t arity;
    int line;
    bool defined;
    bool refused;           // read from a unit the compiler refused in part: a definition whose body was refused has none
    bool member = false;    // a member function from the function table (W132), keyed by its qualified name
    bool constThis = false;
};

// A written class as cppparse's diagram draws it (DiagramNode's facts), from TypeTable's classes and the function table.
struct HealthClass {
    std::string tag, title, file;       // "geom::Shape", "class geom::Shape"; file is its first member function's
    std::vector<std::string> fields, fieldTypes, methods;
    std::vector<std::string> bases;     // a direct base's tag
    std::string baseMarks;              // two per base: its access symbol ('+', '#', '-'), then 'v' if virtual, else ' '
    bool abstract = false;
};

class Typer;

// The unit's live functions' findings and an E100 per "file:line:name" noted missing, in cppparse's order; W140 and W141
// where `typer` gives a function's declared return type.
std::vector<HealthFinding> healthChecks(const syntax::Tree &tree, const Source &src, const std::vector<std::string> &missing,
                                        const Typer *typer = nullptr);
// The unit's namespace-scope functions, declared or defined, appended to `out`.
void healthFunctions(const syntax::Tree &tree, const Source &src, std::vector<HealthFunction> &out);
// The unit's written member functions, from the function table (no syntax node holds an in-class declaration): W132's.
void healthMembers(const Typer &typer, const Source &src, std::vector<HealthFunction> &out);
// The project rules over every unit's functions: W133, a declaration no unit defines; W132, a member none defines.
std::vector<HealthFinding> healthProject(const std::vector<HealthFunction> &functions);
// cppparse's text report (renderHealthText) of the units named `inputs`, as one project: a row two units share, once.
// format "html": cppparse's HTML page (renderHtmlReport) with its Health section alone - cards and the Error List table;
// "pdf": renderPdfReport's title page and the text report's pages, with no diagram.
std::string healthReport(const std::vector<std::string> &inputs, std::vector<HealthFinding> findings,
                         const std::string &format = "text");
// renderSvg's class diagram of the classes every unit wrote: inheritance, member-of-type and nesting edges, cppparse's layout.
std::string healthSvg(const std::string &title, const std::vector<HealthClass> &classes);

}   // namespace sema
