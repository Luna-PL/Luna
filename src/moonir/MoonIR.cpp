#include "MoonIR.h"
#include "../core/TypeLayout.h"
#include "../core/TypeRelations.h"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>

namespace moon {

namespace {

void appendIdentityPart(std::string& output, const std::string& part) {
    output += std::to_string(part.size());
    output += ':';
    output += part;
    output += ';';
}

} // namespace

LambdaExpr::~LambdaExpr() = default;

std::string canonicalAbiLayout(const TypeRecord& type) {
    std::string result = "luna.abi-layout.v1;";
    appendIdentityPart(result, std::to_string(type.layoutAbiVersion));
    appendIdentityPart(result, std::to_string(type.valueSize));
    appendIdentityPart(result, std::to_string(type.valueAlignment));
    appendIdentityPart(result, type.abiLayout);
    return result;
}

std::string canonicalContract(const DeclarationRecord& declaration) {
    return luna::sysmeta::canonicalDeclarationContract(
        declaration.kind, declaration.type, declaration.sysmeta,
        declaration.dropGlue.symbol,
        declaration.dropGlue.contract);
}

void Module::rebuildIndexes() {
    typesById.clear();
    for (size_t index = 0; index < typeTable.size(); ++index)
        typesById[typeTable[index].id.value] = index;
    declarationRecordsById.clear();
    declarationRecordsBySymbol.clear();
    declarationRecordsByLinkage.clear();
    for (size_t index = 0; index < declarationTable.size(); ++index) {
        const auto& declaration = declarationTable[index];
        declarationRecordsById[declaration.id] = index;
        declarationRecordsBySymbol[declaration.symbolId.value] = index;
        if (!declaration.linkageName.empty())
            declarationRecordsByLinkage[declaration.linkageName] = index;
    }
    declarationsById.clear();
    functionsBySymbol.clear();
    fragmentsBySymbol.clear();
    slotsBySymbol.clear();
    for (auto& declaration : declarations) {
        if (!declaration) continue;
        declarationsById[declaration->declarationId] = declaration.get();
        if (auto* function = dynamic_cast<FunctionDecl*>(declaration.get())) {
            const auto& symbol = function->generatedSymbolName.empty()
                ? function->name : function->generatedSymbolName;
            functionsBySymbol[symbol] = function;
        } else if (auto* fragment = dynamic_cast<FragmentDecl*>(declaration.get())) {
            const auto& symbol = fragment->generatedSymbolName.empty()
                ? fragment->name : fragment->generatedSymbolName;
            fragmentsBySymbol[symbol] = fragment;
        } else if (auto* slot = dynamic_cast<SlotDecl*>(declaration.get())) {
            const auto& symbol = slot->generatedSymbolName.empty()
                ? slot->name : slot->generatedSymbolName;
            slotsBySymbol[symbol] = slot;
        } else if (auto* implementation = dynamic_cast<ImplDecl*>(declaration.get())) {
            for (auto& method : implementation->methods) {
                if (!method) continue;
                const auto& symbol = method->generatedSymbolName.empty()
                    ? method->name : method->generatedSymbolName;
                functionsBySymbol[symbol] = method.get();
            }
        }
    }
}

TypeRef Module::registerType(const TypePtr& type) {
    if (!type) return {};
    if (typeTableSealed)
        throw std::logic_error("cannot register a type after the MoonIR type table is sealed");
    if (!type->effectRequirements.empty() &&
        type->kind != TypeKind::Function && type->kind != TypeKind::Closure)
        throw std::logic_error(
            "open effect requirements belong only to callable types");
    if (type->isOnceClosure && type->kind != TypeKind::Closure)
        throw std::logic_error("one-shot callability belongs only to closure types");
    for (const auto& operation : type->effectRequirements.operations())
        if (operation.empty())
            throw std::logic_error(
                "unresolved effect operation cannot enter MoonIR");
    const auto canonicalTypeValue = luna::types::canonicalType(type);
    const auto id = luna::types::typeId(type);

    TypeRecord record;
    record.id = id;
    record.shapeId = luna::types::shapeId(type);
    record.domain = type->domain;
    record.identityMode = type->identityMode;
    record.kind = type->kind;
    record.sysmeta = type->sysmeta;
    const auto resource = resourceContractForType(type);
    record.sysmeta.resource.usage = resource.usage;
    record.sysmeta.resource.cleanup = resource.cleanup;
    record.sysmeta.resource.cleanupRequired = resource.cleanupRequired;
    record.sysmeta.resource.recursiveCleanup = resource.recursiveCleanup;
    record.sysmeta.resource.lifetime = resource.lifetime;
    record.sysmeta.resource.relation = resource.relation;
    record.displayName = type->toString();
    record.sourceName = type->name;
    record.declarationLinkageName = type->declarationLinkageName;
    record.nominalDeclarationId = type->nominalId;
    record.typeParameterNames = type->typeParams;
    record.arrayLength = type->arrayLength;
    record.isMutable = type->isMutable;
    record.parameterContracts = type->paramContracts;
    record.returnContract = type->returnContract;
    record.iteratorMode = type->iteratorMode;
    record.effectRequirements = type->effectRequirements;
    record.isOnceClosure = type->isOnceClosure;
    record.inferenceId = type->inferenceId;
    record.canonicalType = canonicalTypeValue;
    record.canonicalShape = luna::types::canonicalShape(type);
    record.valueSize = luna::layout::valueSize(type);
    record.valueAlignment = luna::layout::valueAlignment(type);
    if (type->kind == TypeKind::Enum ||
        type->kind == TypeKind::Result) {
        record.layoutAbiVersion =
            luna::layout::InlineAdtAbiVersion;
        record.abiLayout =
            luna::layout::inlineAdtLayoutSignature(type);
    }
    record.canonicalAbiLayout = canonicalAbiLayout(record);
    record.abiLayoutId = luna::identity::abiLayoutIdFromCanonical(
        record.canonicalAbiLayout);
    record.sysmeta.identity.type = record.id;
    record.sysmeta.identity.shape = record.shapeId;
    record.sysmeta.identity.abiLayout = record.abiLayoutId;
    const auto addReference = [&](const TypePtr& referenced) {
        if (referenced) record.referencedTypeIds.push_back(luna::types::typeId(referenced));
    };
    const auto referenceOf = [&](const TypePtr& referenced) {
        return referenced ? luna::types::typeId(referenced) : TypeRef{};
    };
    record.innerTypeId = referenceOf(type->inner);
    record.returnTypeId = referenceOf(type->returnType);
    for (const auto& argument : type->typeArgs)
        record.typeArgumentIds.push_back(referenceOf(argument));
    for (const auto& parameter : type->paramTypes)
        record.parameterTypeIds.push_back(referenceOf(parameter));
    for (const auto& field : type->fields)
        record.fields.push_back({field.name, referenceOf(field.type)});
    for (const auto& field : type->capturedFields)
        record.capturedFields.push_back({field.name, referenceOf(field.type)});
    for (const auto& variant : type->variants) {
        TypeVariantRecord frozen;
        frozen.name = variant.name;
        for (const auto& field : variant.fields)
            frozen.fields.push_back(referenceOf(field));
        record.variants.push_back(std::move(frozen));
    }
    addReference(type->inner);
    addReference(type->returnType);
    for (const auto& argument : type->typeArgs) addReference(argument);
    for (const auto& parameter : type->paramTypes) addReference(parameter);
    for (const auto& field : type->fields) addReference(field.type);
    for (const auto& field : type->capturedFields) addReference(field.type);
    for (const auto& variant : type->variants)
        for (const auto& field : variant.fields) addReference(field);

    const auto payloadRank = [](const TypeRecord& candidate) {
        size_t rank = candidate.typeArgumentIds.size() +
            candidate.parameterTypeIds.size() + candidate.fields.size() +
            candidate.capturedFields.size();
        if (!candidate.innerTypeId.empty()) ++rank;
        if (!candidate.returnTypeId.empty()) ++rank;
        for (const auto& variant : candidate.variants)
            rank += 1 + variant.fields.size();
        return rank;
    };
    for (auto& existing : typeTable) {
        if (existing.id != id) continue;
        if (existing.canonicalType != canonicalTypeValue)
            throw std::logic_error(
                "colliding canonical payloads for MoonIR TypeId '" +
                id.value + "'");
        if (existing.canonicalShape == record.canonicalShape) return id;
        const size_t existingRank = payloadRank(existing);
        const size_t candidateRank = payloadRank(record);
        if (candidateRank < existingRank) return id;
        if (candidateRank == existingRank)
            throw std::logic_error(
                "conflicting frozen payloads for MoonIR TypeId '" +
                id.value + "'");

        // A nominal forward placeholder and its completed declaration share
        // one TypeId. Prefer the strictly richer payload regardless of
        // registration order, then close any newly exposed graph edges.
        existing = std::move(record);
        registerType(type->inner);
        registerType(type->returnType);
        for (const auto& argument : type->typeArgs) registerType(argument);
        for (const auto& parameter : type->paramTypes) registerType(parameter);
        for (const auto& field : type->fields) registerType(field.type);
        for (const auto& field : type->capturedFields)
            registerType(field.type);
        for (const auto& variant : type->variants)
            for (const auto& field : variant.fields) registerType(field);
        return id;
    }
    typeTable.push_back(std::move(record));

    registerType(type->inner);
    registerType(type->returnType);
    for (const auto& argument : type->typeArgs) registerType(argument);
    for (const auto& parameter : type->paramTypes) registerType(parameter);
    for (const auto& field : type->fields) registerType(field.type);
    for (const auto& variant : type->variants)
        for (const auto& field : variant.fields) registerType(field);
    return id;
}

void Module::sealTypeTable() {
    if (typeTableSealed) return;
    std::sort(typeTable.begin(), typeTable.end(),
              [](const TypeRecord& left, const TypeRecord& right) {
                  return left.id.value < right.id.value;
              });
    typeTableSealed = true;
    rebuildIndexes();

    // Forward nominal placeholders may be distinct frontend objects from
    // their completed declarations. Normalize every derived identity/layout
    // from the closed frozen graph, never from that construction topology.
    TypeMaterializer materializer(*this);
    for (auto& record : typeTable) {
        const TypePtr restored = materializer.materialize(record.id);
        if (!restored || luna::types::canonicalType(restored) !=
                record.canonicalType ||
            luna::types::typeId(restored) != record.id)
            throw std::logic_error(
                "frozen MoonIR payload changes TypeId '" +
                record.id.value + "' during sealing");

        record.canonicalShape = luna::types::canonicalShape(restored);
        record.shapeId = luna::types::shapeId(restored);
        record.valueSize = luna::layout::valueSize(restored);
        record.valueAlignment = luna::layout::valueAlignment(restored);
        record.layoutAbiVersion = 0;
        record.abiLayout.clear();
        if (record.kind == TypeKind::Enum ||
            record.kind == TypeKind::Result) {
            record.layoutAbiVersion = luna::layout::InlineAdtAbiVersion;
            record.abiLayout =
                luna::layout::inlineAdtLayoutSignature(restored);
        }
        record.canonicalAbiLayout = canonicalAbiLayout(record);
        record.abiLayoutId = luna::identity::abiLayoutIdFromCanonical(
            record.canonicalAbiLayout);
        const auto resource = resourceContractForType(restored);
        record.sysmeta.resource.usage = resource.usage;
        record.sysmeta.resource.cleanup = resource.cleanup;
        record.sysmeta.resource.cleanupRequired = resource.cleanupRequired;
        record.sysmeta.resource.recursiveCleanup = resource.recursiveCleanup;
        record.sysmeta.resource.lifetime = resource.lifetime;
        record.sysmeta.resource.relation = resource.relation;
        record.sysmeta.identity.type = record.id;
        record.sysmeta.identity.shape = record.shapeId;
        record.sysmeta.identity.abiLayout = record.abiLayoutId;
    }

    // Declaration contracts are part of the same sealed snapshot. A
    // declaration may have been lowered while one of its nominal children
    // was still a forward placeholder, so refresh the type-derived portions
    // after the type graph has reached its canonical closed form.
    for (auto& declaration : declarationTable) {
        if (const auto* type = findType(declaration.type)) {
            declaration.sysmeta.resource = type->sysmeta.resource;
            if (type->kind == TypeKind::Slot ||
                type->kind == TypeKind::Fragment)
                declaration.sysmeta.control = type->sysmeta.control;
        }
        declaration.canonicalContract = canonicalContract(declaration);
        declaration.contractId = luna::identity::contractIdFromCanonical(
            declaration.canonicalContract);
        declaration.sysmeta.identity.symbol = declaration.symbolId;
        declaration.sysmeta.identity.contract = declaration.contractId;
    }
}

const TypeRecord* Module::findType(const TypeRef& id) const {
    if (!typeTableSealed) {
        for (const auto& type : typeTable)
            if (type.id == id) return &type;
        return nullptr;
    }
    auto found = typesById.find(id.value);
    if (found == typesById.end() || found->second >= typeTable.size()) return nullptr;
    return &typeTable[found->second];
}

const BasicBlock* ControlFlowGraph::findBlock(BlockId id) const {
    return !id.empty() && id.value < blocks.size() &&
                   blocks[id.value].id == id
        ? &blocks[id.value] : nullptr;
}

const RegionRecord* ControlFlowGraph::findRegion(RegionId id) const {
    return !id.empty() && id.value < regions.size() &&
                   regions[id.value].id == id
        ? &regions[id.value] : nullptr;
}

const ScopeRecord* ControlFlowGraph::findScope(ScopeId id) const {
    return !id.empty() && id.value < scopes.size() &&
                   scopes[id.value].id == id
        ? &scopes[id.value] : nullptr;
}

const LocalRecord* ControlFlowGraph::findLocal(LocalId id) const {
    return !id.empty() && id.value < locals.size() &&
                   locals[id.value].id == id
        ? &locals[id.value] : nullptr;
}

const CleanupRecord* ControlFlowGraph::findCleanup(CleanupId id) const {
    return !id.empty() && id.value < cleanups.size() &&
                   cleanups[id.value].id == id
        ? &cleanups[id.value] : nullptr;
}

std::optional<RuntimeRefApplyFlowPlan> planRuntimeRefApplyFlow(
    const ControlFlowGraph& graph, std::string& error) {
    error.clear();
    RuntimeRefApplyFlowPlan plan;
    plan.activeByBlock.resize(graph.blocks.size());
    std::unordered_set<uint32_t> marked;
    for (const auto& binding : graph.runtimeRefApplies) {
        const auto* region = graph.findRegion(binding.region);
        if (!region || region->kind != RegionKind::Apply ||
            !marked.insert(binding.region.value).second) {
            error = "Ref apply flow has a missing, wrong-kind or duplicate region";
            return std::nullopt;
        }
    }
    for (const auto& block : graph.blocks) {
        if (!graph.findBlock(block.id)) {
            error = "Ref apply flow has an invalid canonical block";
            return std::nullopt;
        }
        std::unordered_set<uint32_t> seen;
        std::vector<RegionId> active;
        for (RegionId current = block.region; !current.empty();) {
            const auto* region = graph.findRegion(current);
            if (!region || !seen.insert(current.value).second) {
                error = "Ref apply flow has a missing or cyclic region ancestor";
                return std::nullopt;
            }
            if (marked.count(current.value)) active.push_back(current);
            current = region->parent;
        }
        std::reverse(active.begin(), active.end());
        plan.activeByBlock[block.id.value] = std::move(active);
    }
    const auto* entry = graph.findBlock(graph.entry);
    if (!entry || !plan.activeByBlock[entry->id.value].empty()) {
        error = "Ref apply flow starts inside an unconstructed context";
        return std::nullopt;
    }
    for (const auto& block : graph.blocks) {
        const auto& source = plan.activeByBlock[block.id.value];
        const auto appendEdge = [&](const ControlEdge& edge) -> bool {
            const auto* target = graph.findBlock(edge.target);
            if (!target) {
                error = "Ref apply flow references a missing successor";
                return false;
            }
            const auto& destination = plan.activeByBlock[target->id.value];
            size_t common = 0;
            while (common < source.size() && common < destination.size() &&
                   source[common] == destination[common])
                ++common;
            RuntimeRefApplyFlowEdge transition;
            transition.source = block.id;
            transition.target = target->id;
            for (size_t index = source.size(); index > common; --index)
                transition.exits.push_back(source[index - 1]);
            for (size_t index = common; index < destination.size(); ++index) {
                const auto* region = graph.findRegion(destination[index]);
                if (!region || region->entry != target->id) {
                    error = "Ref apply flow enters a context without its exact region entry";
                    return false;
                }
                transition.enters.push_back(region->id);
            }
            plan.edges.push_back(std::move(transition));
            return true;
        };
        const auto& term = block.terminator;
        switch (term.kind) {
            case TerminatorKind::Jump:
            case TerminatorKind::Resume:
            case TerminatorKind::Discard:
                if (!appendEdge(term.primary)) return std::nullopt;
                break;
            case TerminatorKind::Branch:
            case TerminatorKind::RuntimeSlot:
                if (!appendEdge(term.primary) || !appendEdge(term.secondary))
                    return std::nullopt;
                break;
            case TerminatorKind::Switch:
                if (!appendEdge(term.primary)) return std::nullopt;
                for (const auto& item : term.cases)
                    if (!appendEdge(item.edge)) return std::nullopt;
                break;
            case TerminatorKind::Return:
            case TerminatorKind::Unreachable:
                if (!source.empty()) {
                    RuntimeRefApplyFlowTerminal terminal;
                    terminal.block = block.id;
                    terminal.kind = term.kind;
                    terminal.exits.assign(source.rbegin(), source.rend());
                    plan.terminals.push_back(std::move(terminal));
                }
                break;
            case TerminatorKind::Invalid:
                error = "Ref apply flow has an invalid terminator";
                return std::nullopt;
        }
    }
    return plan;
}

bool isExhaustiveResultDefault(
    const ControlFlowGraph& graph, const Module& module,
    const RuntimeRefApplyFlowPlan& flow, BlockId block) {
    const auto* target = graph.findBlock(block);
    if (!target || target->terminator.kind != TerminatorKind::Unreachable)
        return false;
    bool hasIncomingDefault = false;
    for (const auto& edge : flow.edges) {
        if (edge.target != block) continue;
        const auto* source = graph.findBlock(edge.source);
        if (!source || source->terminator.kind != TerminatorKind::Switch ||
            source->terminator.primary.target != block ||
            !edge.enters.empty() || !edge.exits.empty())
            return false;
        const auto* type = module.findType(source->terminator.switchType);
        const auto& cases = source->terminator.cases;
        if (!type || type->kind != TypeKind::Result || cases.size() != 2 ||
            cases[0].tag == cases[1].tag ||
            (cases[0].tag != 0 && cases[0].tag != 1) ||
            (cases[1].tag != 0 && cases[1].tag != 1) ||
            cases[0].edge.target == block || cases[1].edge.target == block)
            return false;
        hasIncomingDefault = true;
    }
    return hasIncomingDefault;
}

const DeclarationRecord* Module::findDeclaration(
    const SymbolRef& symbol) const {
    auto found = declarationRecordsBySymbol.find(symbol.value);
    if (found == declarationRecordsBySymbol.end() ||
        found->second >= declarationTable.size())
        return nullptr;
    return &declarationTable[found->second];
}

const DeclarationRecord* Module::findDeclaration(
    const DeclarationRef& reference) const {
    const auto* declaration = findDeclaration(reference.symbol);
    return declaration && declaration->contractId == reference.contract
        ? declaration : nullptr;
}

const DeclarationRecord* Module::findDeclarationById(
    const std::string& id) const {
    auto found = declarationRecordsById.find(id);
    if (found == declarationRecordsById.end() ||
        found->second >= declarationTable.size())
        return nullptr;
    return &declarationTable[found->second];
}

const DeclarationRecord* Module::findDeclarationByLinkage(
    const std::string& linkage) const {
    auto found = declarationRecordsByLinkage.find(linkage);
    if (found == declarationRecordsByLinkage.end() ||
        found->second >= declarationTable.size())
        return nullptr;
    return &declarationTable[found->second];
}

std::optional<DeclarationRef> Module::resolveRuntimeFragmentRefTarget(
    const TypeRef& reference) const {
    if (!typeTableSealed) return std::nullopt;
    const auto* ref = findType(reference);
    if (!ref || ref->kind != TypeKind::RuntimeFragmentRef ||
        ref->domain != luna::types::TypeDomain::Value ||
        ref->identityMode != luna::types::IdentityMode::Structural ||
        ref->innerTypeId.empty())
        return std::nullopt;
    const auto* slotType = findType(ref->innerTypeId);
    if (!slotType || slotType->kind != TypeKind::Slot ||
        slotType->domain != luna::types::TypeDomain::Value ||
        slotType->identityMode != luna::types::IdentityMode::Nominal ||
        slotType->nominalDeclarationId.empty())
        return std::nullopt;
    // Re-derive identity from the frozen nominal edge. A modified innerTypeId
    // with the same shape must not silently retarget the Ref.
    auto nominalSlot = Type::makeSlot({});
    nominalSlot->identityMode = luna::types::IdentityMode::Nominal;
    nominalSlot->nominalId = slotType->nominalDeclarationId;
    const auto nominalRef = Type::makeRuntimeFragmentRef(nominalSlot);
    if (luna::types::typeId(nominalSlot) != slotType->id ||
        luna::types::canonicalType(nominalSlot) !=
            slotType->canonicalType ||
        luna::types::typeId(nominalRef) != ref->id ||
        luna::types::canonicalType(nominalRef) != ref->canonicalType)
        return std::nullopt;
    const auto* slot = findDeclarationById(slotType->nominalDeclarationId);
    if (!slot || slot->kind != DeclarationKind::Slot ||
        slot->id != slotType->nominalDeclarationId ||
        slot->type != ref->innerTypeId ||
        slot->symbolId.empty() || slot->contractId.empty() ||
        slot->symbolId != luna::identity::symbolIdFromCanonical(slot->id) ||
        slot->canonicalContract != canonicalContract(*slot) ||
        slot->contractId != luna::identity::contractIdFromCanonical(
            slot->canonicalContract) ||
        slot->sysmeta.identity.symbol != slot->symbolId ||
        slot->sysmeta.identity.contract != slot->contractId)
        return std::nullopt;
    return DeclarationRef{slot->symbolId, slot->contractId};
}

TypePtr TypeMaterializer::materialize(const TypeRef& reference) {
    if (reference.empty()) return nullptr;
    if (auto found = mCache.find(reference.value); found != mCache.end())
        return found->second;
    const auto* record = mModule.findType(reference);
    if (!record) return nullptr;

    // Publish the skeleton before following graph edges so recursive nominal
    // types resolve to the same backend object without frontend pointer
    // identity participating in the process.
    auto result = std::make_shared<Type>();
    mCache.emplace(reference.value, result);
    result->kind = record->kind;
    result->domain = record->domain;
    result->identityMode = record->identityMode;
    result->name = record->sourceName;
    result->declarationLinkageName = record->declarationLinkageName;
    result->nominalId = record->nominalDeclarationId;
    result->typeParams = record->typeParameterNames;
    result->arrayLength = record->arrayLength;
    result->isMutable = record->isMutable;
    result->paramContracts = record->parameterContracts;
    result->returnContract = record->returnContract;
    result->sysmeta = record->sysmeta;
    result->iteratorMode = record->iteratorMode;
    result->effectRequirements = record->effectRequirements;
    result->isOnceClosure = record->isOnceClosure;
    result->inferenceId = record->inferenceId;

    result->inner = materialize(record->innerTypeId);
    result->returnType = materialize(record->returnTypeId);
    for (const auto& argument : record->typeArgumentIds)
        result->typeArgs.push_back(materialize(argument));
    for (const auto& parameter : record->parameterTypeIds)
        result->paramTypes.push_back(materialize(parameter));
    for (const auto& field : record->fields)
        result->fields.push_back({field.name, materialize(field.type)});
    for (const auto& field : record->capturedFields)
        result->capturedFields.push_back(
            {field.name, materialize(field.type)});
    for (const auto& variant : record->variants) {
        TypeVariant restored;
        restored.name = variant.name;
        for (const auto& field : variant.fields)
            restored.fields.push_back(materialize(field));
        result->variants.push_back(std::move(restored));
    }
    return result;
}

const char* retentionName(Retention retention) {
    switch (retention) {
        case Retention::CompileTime: return "compile_time";
        case Retention::Runtime: return "runtime";
    }
    return "unknown";
}

const char* declarationKindName(DeclarationKind kind) {
    switch (kind) {
        case DeclarationKind::Function: return "function";
        case DeclarationKind::Fragment: return "fragment";
        case DeclarationKind::Struct: return "struct";
        case DeclarationKind::Enum: return "enum";
        case DeclarationKind::Trait: return "trait";
        case DeclarationKind::Implementation: return "implementation";
        case DeclarationKind::MetadataSchema: return "metadata_schema";
        case DeclarationKind::Slot: return "slot";
    }
    return "unknown";
}

const char* costKindName(CostKind kind) {
    switch (kind) {
        case CostKind::MachineCode: return "machine_code";
        case CostKind::GenericInstantiation: return "generic_instantiation";
        case CostKind::RuntimeDescriptor: return "runtime_descriptor";
        case CostKind::RuntimeMetadata: return "runtime_metadata";
        case CostKind::KernelCode: return "kernel_code";
        case CostKind::ReservedCapability: return "reserved_capability";
    }
    return "unknown";
}

const char* operatorName(Operator op) {
    switch (op) {
        case Operator::Add: return "add";
        case Operator::Subtract: return "sub";
        case Operator::Multiply: return "mul";
        case Operator::Divide: return "div";
        case Operator::Remainder: return "rem";
        case Operator::Assign: return "assign";
        case Operator::AddAssign: return "add_assign";
        case Operator::SubtractAssign: return "sub_assign";
        case Operator::MultiplyAssign: return "mul_assign";
        case Operator::DivideAssign: return "div_assign";
        case Operator::RemainderAssign: return "rem_assign";
        case Operator::BitAndAssign: return "and_assign";
        case Operator::BitOrAssign: return "or_assign";
        case Operator::BitXorAssign: return "xor_assign";
        case Operator::ShiftLeftAssign: return "shl_assign";
        case Operator::ShiftRightAssign: return "shr_assign";
        case Operator::Equal: return "eq";
        case Operator::NotEqual: return "ne";
        case Operator::Less: return "lt";
        case Operator::LessEqual: return "le";
        case Operator::Greater: return "gt";
        case Operator::GreaterEqual: return "ge";
        case Operator::ShiftLeft: return "shl";
        case Operator::ShiftRight: return "shr";
        case Operator::LogicalAnd: return "logical_and";
        case Operator::LogicalOr: return "logical_or";
        case Operator::BitAnd: return "bit_and";
        case Operator::BitOr: return "bit_or";
        case Operator::BitXor: return "bit_xor";
        case Operator::LogicalNot: return "logical_not";
        case Operator::BitNot: return "bit_not";
        case Operator::Dereference: return "deref";
        case Operator::Negate: return "neg";
    }
    return "unknown";
}

const char* regionKindName(RegionKind kind) {
    switch (kind) {
        case RegionKind::Function: return "function";
        case RegionKind::Lambda: return "lambda";
        case RegionKind::Fragment: return "fragment";
        case RegionKind::Continuation: return "continuation";
        case RegionKind::Lexical: return "lexical";
        case RegionKind::Loop: return "loop";
        case RegionKind::MatchArm: return "match_arm";
        case RegionKind::Apply: return "apply";
    }
    return "unknown";
}

const char* terminatorKindName(TerminatorKind kind) {
    switch (kind) {
        case TerminatorKind::Invalid: return "invalid";
        case TerminatorKind::Jump: return "jump";
        case TerminatorKind::Branch: return "branch";
        case TerminatorKind::Switch: return "switch";
        case TerminatorKind::Return: return "return";
        case TerminatorKind::Resume: return "resume";
        case TerminatorKind::Discard: return "discard";
        case TerminatorKind::Unreachable: return "unreachable";
        case TerminatorKind::RuntimeSlot: return "runtime_slot";
    }
    return "unknown";
}

const char* typeDomainName(luna::types::TypeDomain domain) {
    switch (domain) {
        case luna::types::TypeDomain::Value: return "value";
        case luna::types::TypeDomain::Meta: return "meta";
        case luna::types::TypeDomain::Compiler: return "compiler";
        case luna::types::TypeDomain::Inference: return "inference";
        case luna::types::TypeDomain::Error: return "error";
    }
    return "invalid";
}

const char* identityModeName(luna::types::IdentityMode mode) {
    switch (mode) {
        case luna::types::IdentityMode::Structural: return "structural";
        case luna::types::IdentityMode::Nominal: return "nominal";
        case luna::types::IdentityMode::Builtin: return "builtin";
        case luna::types::IdentityMode::MetaSchema: return "meta_schema";
        case luna::types::IdentityMode::CompilerIntrinsic: return "compiler_intrinsic";
        case luna::types::IdentityMode::Inference: return "inference";
        case luna::types::IdentityMode::Error: return "error";
    }
    return "invalid";
}

bool isCompilerIntrinsicName(const std::string& name) {
    static const std::unordered_set<std::string> names = {
        "print", "panic", "slice", "new", "free", "clone",
        "popcount_u32",
        "range", "metadata", "select_unique",
        "type_of", "type_kind", "type_id", "type_shape",
        "type_domain", "type_nominal",
        "type_size", "type_alignment",
        "type_field_count", "type_field_name", "type_field_type",
        "type_variant_count", "type_variant_name",
        "type_variant_field_count",
        "type_is_struct", "type_is_enum",
        "type_is_nominal", "type_is_meta", "type_is_structural",
        "type_is_reference", "type_is_result", "type_is_array",
        "type_is_closure", "type_is_optional",
        "type_same", "type_same_shape", "type_abi_compatible",
        "declaration_id", "declaration_name", "declaration_module",
        "declaration_package", "declaration_at", "declaration_count",
        "declaration_of", "declaration_signature",
        "declaration_has_metadata",
        "is_ok", "is_err", "unwrap", "unwrap_err",
        "Ok", "Err", "pointer_cast", "drop_callback",
        "__luna_runtime_fragment_resume_v1",
        "gpu_alloc_i32", "gpu_copy_from_host_i32",
        "gpu_copy_to_host_i32", "gpu_free",
        "gpu_load_i32", "gpu_store_i32",
    };
    return names.count(name) > 0;
}

} // namespace moon
