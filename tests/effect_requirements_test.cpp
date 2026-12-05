#include "../src/core/EffectRequirements.h"
#include "../src/core/TypeRelations.h"
#include "../src/core/TypeSystem.h"

#include <cstdlib>
#include <iostream>

using luna::effects::BindError;
using luna::effects::EnvironmentContract;
using luna::effects::OperationKey;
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
    const OperationKey read{SymbolId{"symbol_read"}, {}};
    const OperationKey log{SymbolId{"symbol_log"}, {}};
    const OperationKey fail{SymbolId{"symbol_fail"}, {}};
    const OperationKey readInt{SymbolId{"symbol_read"},
                               {luna::identity::TypeId{"type_i32"}}};
    const OperationKey readString{SymbolId{"symbol_read"},
                                  {luna::identity::TypeId{"type_string"}}};
    const Requirements input{{log, read, read}};
    require(input.operations().size() == 2, "requirements must be canonicalized");

    auto generic = luna::effects::bind(Requirements{{readInt}},
                                       EnvironmentContract{{readString}, {}});
    require(generic && generic.remaining == Requirements{{readInt}} &&
                !luna::effects::canInvoke(generic.remaining),
            "a handler for another generic instance cannot discharge the demand");
    auto matchingGeneric = luna::effects::bind(Requirements{{readInt}},
                                               EnvironmentContract{{readInt}, {}});
    require(matchingGeneric && luna::effects::canInvoke(matchingGeneric.remaining),
            "a handler for the same generic instance closes the demand");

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

    auto invalid = luna::effects::bind(Requirements{{OperationKey{}}},
                                       EnvironmentContract{{read}, {}});
    require(!invalid && invalid.error == BindError::EmptyIdentity,
            "unresolved operations must not enter a type contract");
    auto unresolvedGeneric = luna::effects::bind(
        Requirements{{OperationKey{SymbolId{"symbol_read"},
                                   {luna::identity::TypeId{}}}}},
        EnvironmentContract{{read}, {}});
    require(!unresolvedGeneric && unresolvedGeneric.error == BindError::EmptyIdentity,
            "unresolved generic arguments must not enter a type contract");

    require(luna::effects::canInvoke(Requirements{}),
            "a pure function remains callable without an environment");

    const auto integer = Type::makePrimitive(TypeKind::I32);
    const auto plain = Type::makeFunction({}, integer);
    const auto needsInt = Type::makeFunction({}, integer, {}, {}, {readInt});
    const auto needsString = Type::makeFunction({}, integer, {}, {}, {readString});
    require(luna::types::sameType(plain, Type::makeFunction({}, integer)) &&
                !luna::types::sameType(plain, needsInt) &&
                !luna::types::sameType(needsInt, needsString) &&
                !luna::types::sameShape(needsInt, needsString),
            "open demands must participate in callable type identity");
    const auto closure = Type::makeClosure({}, integer, {}, {}, {}, {readInt});
    require(closure->effectRequirements == Requirements{{readInt}} &&
                !luna::types::sameType(closure, Type::makeClosure({}, integer)),
            "a closure must retain its open demands in its type");
    return 0;
}
