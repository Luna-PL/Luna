#pragma once

#include "StableIdentity.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace luna::effects {

// Resolved operation identities, never source spellings. A generic operation's
// type arguments are part of its identity: Read<i32> and Read<string> must
// never satisfy each other's handler requirements. The frontend supplies
// canonical TypeIds after instantiation, rather than raw Type pointers.
struct OperationKey {
    identity::SymbolId symbol;
    std::vector<identity::TypeId> typeArguments;

    bool empty() const {
        if (symbol.empty()) return true;
        for (const auto& argument : typeArguments)
            if (argument.empty()) return true;
        return false;
    }
    bool operator==(const OperationKey& other) const {
        return symbol == other.symbol && typeArguments == other.typeArguments;
    }
    bool operator<(const OperationKey& other) const {
        if (symbol.value != other.symbol.value)
            return symbol.value < other.symbol.value;
        return std::lexicographical_compare(
            typeArguments.begin(), typeArguments.end(),
            other.typeArguments.begin(), other.typeArguments.end(),
            [](const auto& a, const auto& b) { return a.value < b.value; });
    }
};

// Resolved operation instances, never source spellings. This deliberately
// lives below the frontend: both source types and a verifier can use the same
// binding rule without consulting an AST or a symbol table.
class Requirements {
public:
    Requirements() = default;
    Requirements(std::initializer_list<OperationKey> operations)
        : Requirements(std::vector<OperationKey>(operations)) {}
    explicit Requirements(std::vector<OperationKey> operations)
        : mOperations(std::move(operations)) {
        std::sort(mOperations.begin(), mOperations.end(),
                  [](const auto& a, const auto& b) { return a < b; });
        mOperations.erase(std::unique(mOperations.begin(), mOperations.end(),
                                      [](const auto& a, const auto& b) { return a == b; }),
                          mOperations.end());
    }

    const std::vector<OperationKey>& operations() const { return mOperations; }
    bool empty() const { return mOperations.empty(); }
    bool contains(const OperationKey& id) const {
        return std::binary_search(mOperations.begin(), mOperations.end(), id,
                                  [](const auto& a, const auto& b) { return a < b; });
    }

    Requirements difference(const Requirements& handled) const {
        std::vector<OperationKey> remaining;
        for (const auto& id : mOperations)
            if (!handled.contains(id)) remaining.push_back(id);
        return Requirements(std::move(remaining));
    }

    Requirements unite(const Requirements& other) const {
        auto combined = mOperations;
        combined.insert(combined.end(), other.mOperations.begin(), other.mOperations.end());
        return Requirements(std::move(combined));
    }

    Requirements intersect(const Requirements& other) const {
        std::vector<OperationKey> overlap;
        for (const auto& id : mOperations)
            if (other.contains(id)) overlap.push_back(id);
        return Requirements(std::move(overlap));
    }

    bool operator==(const Requirements& other) const {
        return mOperations == other.mOperations;
    }

private:
    std::vector<OperationKey> mOperations;
};

struct EnvironmentContract {
    Requirements handles;
    // Open demands made by the handler implementation, supplied outside its
    // own delimiter.  A first slice forbids forwarding to the same operation.
    Requirements needs;
};

enum class BindError {
    None,
    EmptyIdentity,
    DuplicateHandler,
    SelfDemand,
    OuterDemandCollision,
};

struct BindResult {
    Requirements remaining;
    Requirements bound;
    BindError error = BindError::None;
    OperationKey conflictingOperation;
    explicit operator bool() const { return error == BindError::None; }
};

// Applying an environment constructs a closure.  It does not execute it.
// The caller must still supply every operation in `remaining` before invoke.
inline BindResult bind(const Requirements& functionNeeds,
                       const EnvironmentContract& environment,
                       const Requirements& alreadyBound = {}) {
    for (const Requirements* set : {&functionNeeds, &environment.handles,
                                    &environment.needs, &alreadyBound}) {
        for (const auto& id : set->operations())
            if (id.empty()) return {{}, {}, BindError::EmptyIdentity, id};
    }
    const auto duplicate = alreadyBound.intersect(environment.handles);
    if (!duplicate.empty())
        return {{}, {}, BindError::DuplicateHandler, duplicate.operations().front()};
    const auto selfDemand = environment.handles.intersect(environment.needs);
    if (!selfDemand.empty())
        return {{}, {}, BindError::SelfDemand, selfDemand.operations().front()};
    // A newly installed handler runs outside the earlier (inner) bindings.
    // Fulfilling its own demands through an already-bound inner handler would
    // require a forwarding/rebinding rule, which this first slice lacks.
    const auto collision = alreadyBound.intersect(environment.needs);
    if (!collision.empty())
        return {{}, {}, BindError::OuterDemandCollision,
                collision.operations().front()};
    return {functionNeeds.difference(environment.handles).unite(environment.needs),
            alreadyBound.unite(environment.handles), BindError::None, {}};
}

// A closed call may start only with all required environments present.  This
// is a conservative check: a path that does not request an operation still
// needs it if the function type declares the possibility.
inline bool canInvoke(const Requirements& remaining) { return remaining.empty(); }

} // namespace luna::effects
