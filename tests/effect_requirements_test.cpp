#include "../src/core/EffectRequirements.h"

#include <cstdlib>
#include <iostream>

using luna::effects::BindError;
using luna::effects::EnvironmentContract;
using luna::effects::Requirements;
using luna::identity::SymbolId;

namespace {
void require(bool condition, const char* description) {
    if (!condition) {
        std::cerr << description << '\n';
        std::exit(1);
    }
}
}

int main() {
    const SymbolId read{"symbol_read"};
    const SymbolId log{"symbol_log"};
    const SymbolId fail{"symbol_fail"};
    const Requirements input{{log, read, read}};
    require(input.operations().size() == 2, "requirements must be canonicalized");

    auto part = luna::effects::bind(input, EnvironmentContract{{read}, {}});
    require(part && part.remaining == Requirements{{log}} &&
                part.bound == Requirements{{read}} &&
                !luna::effects::canInvoke(part.remaining),
            "partial bind must remain open and cannot be invoked");

    auto complete = luna::effects::bind(part.remaining,
                                        EnvironmentContract{{log}, {}}, part.bound);
    require(complete && luna::effects::canInvoke(complete.remaining) &&
                complete.bound == Requirements{{log, read}},
            "a second binding must close the outstanding demand");

    auto handlerNeeds = luna::effects::bind(Requirements{{read}},
                                           EnvironmentContract{{read}, {fail}});
    require(handlerNeeds && handlerNeeds.remaining == Requirements{{fail}},
            "a handler's own open demand must propagate");

    auto duplicate = luna::effects::bind(part.remaining,
                                         EnvironmentContract{{read}, {}}, part.bound);
    require(!duplicate && duplicate.error == BindError::DuplicateHandler &&
                duplicate.conflictingOperation == read,
            "ambiguous repeated handling must be rejected");

    auto recursive = luna::effects::bind(Requirements{{read}},
                                         EnvironmentContract{{read}, {read}});
    require(!recursive && recursive.error == BindError::SelfDemand,
            "same-operation handler demand needs explicit forwarding semantics");

    auto outside = luna::effects::bind(part.remaining,
                                       EnvironmentContract{{log}, {read}}, part.bound);
    require(!outside && outside.error == BindError::OuterDemandCollision,
            "outer handler cannot use a capability bound only in the inner layer");

    auto invalid = luna::effects::bind(Requirements{{SymbolId{}}},
                                       EnvironmentContract{{read}, {}});
    require(!invalid && invalid.error == BindError::EmptyIdentity,
            "unresolved operations must not enter a type contract");

    require(luna::effects::canInvoke(Requirements{}),
            "a pure function remains callable without an environment");
    return 0;
}
