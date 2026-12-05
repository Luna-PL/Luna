#include "TypeSystem.h"
#include "PredefinedTypes.h"
#include "../core/TypeRelations.h"
#include "../parser/AST.h"

TypePtr resolveType(const TypeAST* ast,
                    const std::unordered_map<std::string, TypePtr>& typeBindings) {
    if (!ast) return TyUnit;

    if (auto record = dynamic_cast<const RecordTypeAST*>(ast)) {
        std::vector<TypeField> fields;
        fields.reserve(record->fields.size());
        for (const auto& field : record->fields)
            fields.push_back({
                field.name, resolveType(field.type.get(), typeBindings)});
        return Type::makeRecord(std::move(fields));
    }

    auto named = dynamic_cast<const NamedTypeAST*>(ast);
    if (named) {
        auto predefined = resolvePredefinedType(
            *named, [&](const TypeAST* argument) {
                return resolveType(argument, typeBindings);
            });
        if (predefined.recognized)
            return predefined.error.empty() ? predefined.type : TyUnknown;

        auto it = typeBindings.find(named->name);
        if (it != typeBindings.end()) return it->second;
        if (named->name == "Self") return Type::makeTypeParam("Self");

        auto type = Type::makeStruct(named->name);
        for (auto& arg : named->typeArgs)
            type->typeArgs.push_back(resolveType(arg.get(), typeBindings));
        return type;
    }

    auto ref = dynamic_cast<const RefTypeAST*>(ast);
    if (ref) {
        return Type::makeReference(resolveType(ref->inner.get(), typeBindings),
                                   ref->isMutable);
    }

    auto linear = dynamic_cast<const LinearTypeAST*>(ast);
    if (linear) return resolveType(linear->inner.get(), typeBindings);
    auto affine = dynamic_cast<const AffineTypeAST*>(ast);
    if (affine) return resolveType(affine->inner.get(), typeBindings);

    auto func = dynamic_cast<const FunctionTypeAST*>(ast);
    if (func) {
        TypeVec paramTypes;
        for (auto& pt : func->paramTypes) {
            paramTypes.push_back(resolveType(pt.get(), typeBindings));
        }
        TypePtr retType = resolveType(func->returnType.get(), typeBindings);
        return Type::makeFunction(std::move(paramTypes), retType);
    }

    return TyUnknown;
}

TypePtr ConstraintSolver::fresh() {
    return Type::makeInferenceVar(mNextId++);
}

TypePtr ConstraintSolver::resolve(const TypePtr& type) {
    std::unordered_set<const Type*> active;
    std::function<TypePtr(const TypePtr&)> visit = [&](const TypePtr& item) -> TypePtr {
        if (!item) return TyUnknown;
        if (!active.insert(item.get()).second) return item;
        if (item->kind == TypeKind::InferenceVar) {
            auto it = mBindings.find(item->inferenceId);
            if (it == mBindings.end()) {
                active.erase(item.get());
                return item;
            }
            TypePtr result = visit(it->second);
            it->second = result;
            active.erase(item.get());
            return result;
        }

        if ((item->kind == TypeKind::Reference || item->kind == TypeKind::RawPointer ||
             item->kind == TypeKind::DeviceBuffer || item->kind == TypeKind::Array ||
             item->kind == TypeKind::Slice || item->kind == TypeKind::MetadataView ||
             item->kind == TypeKind::SymbolSet ||
             item->kind == TypeKind::DeclarationView ||
             item->kind == TypeKind::DeclarationRef ||
             item->kind == TypeKind::RuntimeFragmentRef ||
             item->kind == TypeKind::Iterator) && item->inner)
            item->inner = visit(item->inner);
        else if (item->kind == TypeKind::Function || item->kind == TypeKind::Slot ||
                 item->kind == TypeKind::Fragment ||
                 item->kind == TypeKind::Closure) {
            for (auto& param : item->paramTypes) param = visit(param);
            item->returnType = visit(item->returnType);
            if (item->kind == TypeKind::Closure)
                for (auto& field : item->capturedFields)
                    field.type = visit(field.type);
        } else if (item->kind == TypeKind::Record || item->kind == TypeKind::Struct) {
            for (auto& field : item->fields) field.type = visit(field.type);
        } else if (item->kind == TypeKind::Enum) {
            for (auto& variant : item->variants)
                for (auto& field : variant.fields) field = visit(field);
        }
        for (auto& arg : item->typeArgs) arg = visit(arg);
        active.erase(item.get());
        return item;
    };
    return visit(type);
}

bool ConstraintSolver::contains(const TypePtr& type, int id) {
    auto resolved = resolve(type);
    if (!resolved) return false;
    if (resolved->kind == TypeKind::InferenceVar)
        return resolved->inferenceId == id;
    if (resolved->kind == TypeKind::Reference || resolved->kind == TypeKind::RawPointer ||
        resolved->kind == TypeKind::DeviceBuffer || resolved->kind == TypeKind::Array ||
        resolved->kind == TypeKind::MetadataView ||
        resolved->kind == TypeKind::SymbolSet ||
        resolved->kind == TypeKind::DeclarationView ||
        resolved->kind == TypeKind::DeclarationRef ||
        resolved->kind == TypeKind::RuntimeFragmentRef ||
        resolved->kind == TypeKind::Iterator)
        return contains(resolved->inner, id);
    if (resolved->kind == TypeKind::Function || resolved->kind == TypeKind::Slot ||
        resolved->kind == TypeKind::Fragment ||
        resolved->kind == TypeKind::Closure) {
        for (auto& p : resolved->paramTypes)
            if (contains(p, id)) return true;
        if (resolved->kind == TypeKind::Closure)
            for (const auto& field : resolved->capturedFields)
                if (contains(field.type, id)) return true;
        return contains(resolved->returnType, id);
    }
    if (resolved->kind == TypeKind::Record) {
        for (auto& field : resolved->fields)
            if (contains(field.type, id)) return true;
    }
    for (auto& arg : resolved->typeArgs)
        if (contains(arg, id)) return true;
    return false;
}

bool ConstraintSolver::unifyInternal(const TypePtr& lhs, const TypePtr& rhs,
                                     std::string* reason) {
    auto a = resolve(lhs);
    auto b = resolve(rhs);
    if (!a || !b) return true;
    if (a->kind == TypeKind::Unknown || b->kind == TypeKind::Unknown) return true;
    if (a->kind == TypeKind::InferenceVar) {
        if (b->kind == TypeKind::InferenceVar &&
            a->inferenceId == b->inferenceId) return true;
        if (contains(b, a->inferenceId)) {
            if (reason) *reason = "recursive type constraint";
            return false;
        }
        if (mNumericConstraints[a->inferenceId] &&
            b->kind != TypeKind::InferenceVar && !isNumericType(b)) {
            if (reason) *reason = b->toString() + " is not numeric";
            return false;
        }
        if (mBoolConstraints[a->inferenceId] &&
            b->kind != TypeKind::InferenceVar && b->kind != TypeKind::Bool) {
            if (reason) *reason = b->toString() + " is not bool";
            return false;
        }
        if (b->kind == TypeKind::InferenceVar) {
            mNumericConstraints[b->inferenceId] =
                mNumericConstraints[b->inferenceId] || mNumericConstraints[a->inferenceId];
            mBoolConstraints[b->inferenceId] =
                mBoolConstraints[b->inferenceId] || mBoolConstraints[a->inferenceId];
        }
        mBindings[a->inferenceId] = b;
        return true;
    }
    if (b->kind == TypeKind::InferenceVar)
        return unifyInternal(b, a, reason);

    const bool bothProducts =
        (a->kind == TypeKind::Struct || a->kind == TypeKind::Record) &&
        (b->kind == TypeKind::Struct || b->kind == TypeKind::Record);
    if (a->domain != b->domain || (a->kind != b->kind && !bothProducts)) {
        if (reason) *reason = a->toString() + " and " + b->toString() + " are different types";
        return false;
    }
    if (a->isOnceClosure != b->isOnceClosure) {
        if (reason) *reason = "one-shot and reusable closures are different types";
        return false;
    }
    if (!(a->effectRequirements == b->effectRequirements)) {
        if (reason) *reason = "callable effect requirements differ";
        return false;
    }
    // Nominal products normally unify by their declaration ID alone. That
    // shortcut (and structural closure/callable shortcuts below) must not
    // erase an embedded Ref's exact target Slot. Ref-bearing generic wrappers
    // remain conservative until source import/transfer has its own verifier.
    if ((luna::types::containsRuntimeFragmentRef(a) ||
         luna::types::containsRuntimeFragmentRef(b)) &&
        !luna::types::isAbiCompatible(a, b)) {
        if (reason) *reason = "RuntimeFragmentRef target Slot contract differs inside a type";
        return false;
    }
    const bool identityBearing =
        a->identityMode == luna::types::IdentityMode::Nominal ||
        a->identityMode == luna::types::IdentityMode::MetaSchema ||
        b->identityMode == luna::types::IdentityMode::Nominal ||
        b->identityMode == luna::types::IdentityMode::MetaSchema;
    if (identityBearing) {
        if (a->identityMode != b->identityMode || a->nominalId != b->nominalId) {
            if (reason) *reason = a->toString() + " and " + b->toString() +
                                  " are different types";
            return false;
        }
        if (a->typeArgs.size() != b->typeArgs.size()) {
            if (reason) *reason = "generic arguments differ";
            return false;
        }
        for (size_t i = 0; i < a->typeArgs.size(); ++i)
            if (!unifyInternal(a->typeArgs[i], b->typeArgs[i], reason)) return false;
        return true;
    }
    if ((a->kind == TypeKind::Trait || a->kind == TypeKind::TypeParam) &&
        a->name != b->name) {
        if (reason) *reason = a->toString() + " and " + b->toString() + " are different types";
        return false;
    }
    if (a->kind == TypeKind::Reference) {
        if (a->isMutable != b->isMutable) {
            if (reason) *reason = "mutable and shared references are different types";
            return false;
        }
        return unifyInternal(a->inner, b->inner, reason);
    }
    if (a->kind == TypeKind::RuntimeFragmentRef) {
        if (!luna::types::isAbiCompatible(a, b)) {
            if (reason) *reason = "RuntimeFragmentRef targets are not the same nominal Slot contract";
            return false;
        }
        return true;
    }
    if (a->kind == TypeKind::RawPointer || a->kind == TypeKind::DeviceBuffer ||
        a->kind == TypeKind::MetadataView ||
        a->kind == TypeKind::SymbolSet ||
        a->kind == TypeKind::DeclarationView ||
        a->kind == TypeKind::DeclarationRef ||
        a->kind == TypeKind::Iterator) {
        if (a->kind == TypeKind::Iterator &&
            a->iteratorMode != b->iteratorMode) {
            if (reason) *reason = "iterator ownership modes differ";
            return false;
        }
        if (!a->inner || !b->inner) return !a->inner && !b->inner;
        return unifyInternal(a->inner, b->inner, reason);
    }
    if (a->kind == TypeKind::Result) {
        if (a->typeArgs.size() != 2 || b->typeArgs.size() != 2) {
            if (reason) *reason = "Result requires value and error types";
            return false;
        }
        return unifyInternal(a->typeArgs[0], b->typeArgs[0], reason) &&
               unifyInternal(a->typeArgs[1], b->typeArgs[1], reason);
    }
    if (bothProducts) {
        if (a->fields.size() != b->fields.size()) {
            if (reason) *reason = "record field counts differ";
            return false;
        }
        for (size_t i = 0; i < a->fields.size(); ++i) {
            if (a->fields[i].name != b->fields[i].name ||
                !unifyInternal(a->fields[i].type, b->fields[i].type, reason)) {
                if (reason && reason->empty()) *reason = "record fields differ";
                return false;
            }
        }
        return true;
    }
    if (a->kind == TypeKind::Enum) {
        if (a->variants.size() != b->variants.size()) {
            if (reason) *reason = "enum variant counts differ";
            return false;
        }
        for (size_t variant = 0; variant < a->variants.size(); ++variant) {
            if (a->variants[variant].name != b->variants[variant].name ||
                a->variants[variant].fields.size() !=
                    b->variants[variant].fields.size()) {
                if (reason) *reason = "enum variants differ";
                return false;
            }
            for (size_t field = 0;
                 field < a->variants[variant].fields.size(); ++field) {
                if (!unifyInternal(a->variants[variant].fields[field],
                                   b->variants[variant].fields[field], reason))
                    return false;
            }
        }
        return true;
    }
    if (a->kind == TypeKind::Function || a->kind == TypeKind::Slot ||
        a->kind == TypeKind::Fragment) {
        if (a->paramTypes.size() != b->paramTypes.size()) {
            if (reason) *reason = "function arities differ";
            return false;
        }
        for (size_t i = 0; i < a->paramTypes.size(); ++i)
            if (!unifyInternal(a->paramTypes[i], b->paramTypes[i], reason)) return false;
        return unifyInternal(a->returnType, b->returnType, reason);
    }
    return true;
}

bool ConstraintSolver::unify(const TypePtr& lhs, const TypePtr& rhs,
                             std::string* reason) {
    return unifyInternal(lhs, rhs, reason);
}

void ConstraintSolver::requireNumeric(const TypePtr& type) {
    auto resolved = resolve(type);
    if (resolved && resolved->kind == TypeKind::InferenceVar) {
        mNumericConstraints[resolved->inferenceId] = true;
        return;
    }
    // Concrete numeric validation is performed by semantic analysis so it can
    // attach a useful source-level diagnostic.
}

void ConstraintSolver::requireBool(const TypePtr& type) {
    auto resolved = resolve(type);
    if (resolved && resolved->kind == TypeKind::InferenceVar)
        mBoolConstraints[resolved->inferenceId] = true;
}

bool ConstraintSolver::defaultNumeric(const TypePtr& type) {
    auto resolved = resolve(type);
    if (!resolved || resolved->kind != TypeKind::InferenceVar ||
        !mNumericConstraints[resolved->inferenceId])
        return false;
    mBindings[resolved->inferenceId] = TyI32;
    return true;
}

void ConstraintSolver::collectUnresolvedNumeric(const TypePtr& type) {
    auto resolved = resolve(type);
    if (!resolved) return;
    if (resolved->kind == TypeKind::InferenceVar &&
        mNumericConstraints[resolved->inferenceId]) {
        mBindings[resolved->inferenceId] = TyI32;
        return;
    }
    if (resolved->kind == TypeKind::Reference || resolved->kind == TypeKind::RawPointer ||
        resolved->kind == TypeKind::MetadataView ||
        resolved->kind == TypeKind::SymbolSet ||
        resolved->kind == TypeKind::DeclarationView ||
        resolved->kind == TypeKind::DeclarationRef ||
        resolved->kind == TypeKind::RuntimeFragmentRef)
        collectUnresolvedNumeric(resolved->inner);
    if (resolved->kind == TypeKind::Function || resolved->kind == TypeKind::Slot ||
        resolved->kind == TypeKind::Fragment) {
        for (auto& p : resolved->paramTypes) collectUnresolvedNumeric(p);
        collectUnresolvedNumeric(resolved->returnType);
    }
}

void ConstraintSolver::defaultUnconstrainedNumeric() {
    for (int i = 0; i < mNextId; ++i) {
        auto var = Type::makeInferenceVar(i);
        collectUnresolvedNumeric(var);
    }
}

bool ConstraintSolver::hasUnresolved(const TypePtr& type) {
    auto resolved = resolve(type);
    if (!resolved) return false;
    if (resolved->kind == TypeKind::InferenceVar) return true;
    if (resolved->kind == TypeKind::Reference || resolved->kind == TypeKind::RawPointer ||
        resolved->kind == TypeKind::MetadataView ||
        resolved->kind == TypeKind::SymbolSet ||
        resolved->kind == TypeKind::DeclarationView ||
        resolved->kind == TypeKind::DeclarationRef ||
        resolved->kind == TypeKind::RuntimeFragmentRef)
        return hasUnresolved(resolved->inner);
    if (resolved->kind == TypeKind::Function || resolved->kind == TypeKind::Slot ||
        resolved->kind == TypeKind::Fragment) {
        for (auto& p : resolved->paramTypes)
            if (hasUnresolved(p)) return true;
        return hasUnresolved(resolved->returnType);
    }
    if (resolved->kind == TypeKind::Record || resolved->kind == TypeKind::Struct) {
        for (auto& field : resolved->fields)
            if (hasUnresolved(field.type)) return true;
    }
    if (resolved->kind == TypeKind::Enum) {
        for (auto& variant : resolved->variants)
            for (auto& field : variant.fields)
                if (hasUnresolved(field)) return true;
    }
    for (auto& arg : resolved->typeArgs)
        if (hasUnresolved(arg)) return true;
    return false;
}
