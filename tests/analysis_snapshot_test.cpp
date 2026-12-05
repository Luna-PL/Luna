#include "tooling/AnalysisSnapshot.h"

#include "lexer/Lexer.h"
#include "parser/AST.h"
#include "selector/Selector.h"
#include "sema/PredefinedTypes.h"
#include "sema/SemanticAnalysisSupport.h"
#include "sema/SymbolTable.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <unordered_map>

namespace {

bool expect(bool condition, const char* message) {
    if (condition) return true;
    std::cerr << message << '\n';
    return false;
}

bool checkEffectRequests(const std::string& modulePath) {
    using luna::tooling::AnalysisSnapshot;
    const std::string application = R"luna(
package org.luna.module_headers;
module application;

fn answer(value: i32) -> i32 { return value + 1; }
fn ordinary() -> i32 { return answer(0); }
fn relay(value: i32) -> i32 needs [math::integer::answer, answer] {
    let next = compute;
    return next(value);
}
fn compute(value: i32) -> i32 needs [answer, math::integer::answer] {
    effect answer(value);
    return effect math::integer::answer(value);
}
fn main() -> i32 { return ordinary(); }
)luna";
    auto snapshot = AnalysisSnapshot::analyzePathWithOverlays(modulePath, {
        {modulePath + "/01_math.luna", R"luna(
package org.luna.module_headers;
module math::integer;
export fn answer(value: i32) -> i32 { return value; }
)luna"},
        {modulePath + "/02_main.luna", application},
    });
    if (!snapshot.success()) {
        for (const auto& error : snapshot.errors()) std::cerr << diagnostic::render(error) << '\n';
        return false;
    }
    const auto find = [&](const std::string& module, const std::string& name)
        -> const FunctionDecl* {
        for (const auto& declaration : snapshot.program()->declarations) {
            const auto* function = dynamic_cast<const FunctionDecl*>(declaration.get());
            if (function && function->modulePath == module && function->name == name)
                return function;
        }
        return nullptr;
    };
    const auto* compute = find("application", "compute");
    const auto* relay = find("application", "relay");
    const auto* ordinary = find("application", "ordinary");
    const auto* catalog = snapshot.symbolCatalog();
    if (!expect(compute && relay && ordinary && catalog && catalog->valid(),
                "effect fixture omitted a declaration or catalog"))
        return false;
    const auto* first = dynamic_cast<const ExprStmt*>(compute->body->stmts[0].get());
    const auto* last = dynamic_cast<const ReturnStmt*>(compute->body->stmts[1].get());
    const auto* normal = dynamic_cast<const ReturnStmt*>(ordinary->body->stmts[0].get());
    const auto* local = first ? dynamic_cast<const CallExpr*>(first->expr.get()) : nullptr;
    const auto* qualified = last ? dynamic_cast<const CallExpr*>(last->value.get()) : nullptr;
    const auto* call = normal ? dynamic_cast<const CallExpr*>(normal->value.get()) : nullptr;
    if (!expect(local && qualified && call &&
                local->isEffectRequest && qualified->isEffectRequest &&
                local->resolvedEffectOperation && qualified->resolvedEffectOperation &&
                !(*local->resolvedEffectOperation == *qualified->resolvedEffectOperation) &&
                !call->isEffectRequest && !call->resolvedEffectOperation,
                "requests must distinguish nominal operations and ordinary calls"))
        return false;
    const luna::effects::Requirements needs{
        *local->resolvedEffectOperation, *qualified->resolvedEffectOperation};
    if (!expect(compute->effectRequirements == needs && relay->effectRequirements == needs,
                "reordered needs did not match resolved requests and the forwarded contract"))
        return false;
    for (const auto& operation : needs.operations()) {
        if (!expect(catalog->find(operation.symbol) != nullptr,
                    "request identity did not match a catalog symbol"))
            return false;
    }
    const auto* projected = catalog->findDeclaration(
        functionDeclarationIdentity(snapshot.program(), relay));
    if (!expect(projected && projected->type->effectRequirements == needs,
                "catalog projection lost the open callable requirements"))
        return false;

    const std::string operations = R"luna(
fn read(value: i32) -> i32 { return value; }
fn log(value: i32) -> i32 { return value; }
fn compute(value: i32) -> i32 needs [read, log] { return effect read(value); }
)luna";
    auto signatureOnly = AnalysisSnapshot::analyzeSource(R"luna(
fn other() -> i32 { return 8; }
fn operation() -> i32 needs [other] { return effect other(); }
fn request_only() -> i32 needs [operation] { return effect operation(); }
fn ordinary_call() -> i32 needs [other] { return operation(); }
fn identity<T>(value: T) -> T { return value; }
fn forwarded_call() -> i32 needs [other] { let f = identity(operation); return f(); }
fn closed_call() -> i32 { let f = identity(other); return f(); }
fn consume(affine text: string) -> i32 { return 1; }
fn request_move() -> i32 needs [consume] {
    let text = "x";
    return effect consume(move text);
}
fn effect() -> i32 { return 0; }
fn main() -> i32 { return effect(); }
)luna", "effect_signatures.luna");
    if (!signatureOnly.success()) {
        for (const auto& error : signatureOnly.errors())
            std::cerr << diagnostic::render(error) << '\n';
        return false;
    }

    const std::pair<const char*, const char*> rejected[] = {
        {"fn f() -> i32 { return effect read(1); }", "effect request 'read' is missing"},
        {"fn f() -> i32 needs [log] { return effect read(1); }", "effect request 'read' is missing"},
        {"fn f() -> i32 needs [read] { return effect read(true); }", "of effect request 'read'"},
        {"fn f() -> bool needs [read] { return effect read(1); }", "Type constraint failed"},
        {"fn f() -> i32 needs [read] { return effect read(); }", "Argument count mismatch for effect request"},
        {"fn f() -> i32 needs [read] { return compute(1); }", "call to 'compute' requires effects"},
        {"fn f() -> i32 { let g = compute; return g(1); }", "call to 'g' requires effects"},
        {"fn id<T>(value: T) -> T { return value; } "
         "fn f() -> i32 { let ordinary = id(read); let g = id(compute); return g(ordinary(1)); }",
         "call to 'g' requires effects"},
        {"fn f() -> i32 { let g = declaration_of(compute); return g(1); }",
         "call to 'g' requires effects"},
        {"fn f() -> i32 { let g: (i32) -> i32 = compute; return g(1); }",
         "callable effect requirements differ"},
        {"fn f() -> i32 needs [read] { let f = fn() -> i32 { return effect read(1); }; return 0; }",
         "effect request 'read' is missing"},
        {"fn f() -> i32 needs [read, read] { return 0; }", "duplicate effect requirement 'read'"},
        {"fn f() -> i32 needs [absent] { return 0; }", "operation 'absent' must name a unique module function"},
        {"fn f() -> i32 needs [read] { let read = log; return effect read(1); }",
         "operation 'read' must name a unique module function"},
        {"fn op<T>(value: T) -> T { return value; } fn f() -> i32 needs [op] { return 0; }",
         "operation 'op' requires an ordinary non-generic function"},
        {"constexpr fn f() -> i32 needs [read] { return 0; }", "'needs' requires an ordinary"},
        {"constexpr fn f() -> i32 { return effect read(1); }", "effect request 'read' is missing"},
        {"fn main() -> i32 needs [read] { return effect read(1); }", "'needs' requires an ordinary"},
        {"fn clone(affine text: string) -> i32 { return 1; } "
         "fn f() -> i32 needs [clone] { let text = \"x\"; return effect clone(text); }",
         "must be moved explicitly when passed to an owning call"},
    };
    for (const auto& [source, expected] : rejected) {
        auto invalid = AnalysisSnapshot::analyzeSource(operations + source, "effect_requests.luna");
        const auto hasExpectedError = [message = expected](const auto& error) {
            return error.message.find(message) != std::string::npos;
        };
        if (invalid.success() ||
            std::none_of(invalid.errors().begin(), invalid.errors().end(), hasExpectedError)) {
            std::cerr << "expected " << expected << " for " << source << '\n';
            for (const auto& error : invalid.errors()) std::cerr << diagnostic::render(error) << '\n';
            return false;
        }
    }
    return true;
}

bool checkInlineEffectRejections() {
    using luna::tooling::AnalysisSnapshot;
    struct Case {
        const char* handler;
        const char* computation;
        const char* diagnostic;
    };
    const Case cases[] = {
        {"let thunk = resume(k, arg); thunk(); return thunk();",
         "let answer = effect operation(1); return answer;", "use after move of 'thunk'"},
        {"let a = resume(k, arg); let b = resume(k, arg); return a();",
         "let answer = effect operation(1); return answer;", "closure capture after move"},
        {"abort(k); abort(k); return arg;",
         "let answer = effect operation(1); return answer;", "move after move"},
        {"let thunk = resume(k, arg); abort(k); return thunk();",
         "let answer = effect operation(1); return answer;", "move after move"},
        {"let thunk = resume(k, true); return thunk();",
         "let answer = effect operation(1); return answer;", "bool and i32 are different types"},
        {"let thunk = resume(k, arg); return move thunk;",
         "let answer = effect operation(1); return answer;", "closure(...) and i32 are different types"},
        {"abort(k); return arg;",
         "let answer = effect operation(true); return answer;", "bool and i32 are different types"},
        {"abort(k); return arg;",
         "let answer = effect other(1); return answer;", "does not match the inline handler"},
        {"abort(k); return arg;",
         "let answer = effect operation(1); return effect operation(answer);", "missing from"},
        {"abort(k); return arg;",
         "let prefix = 1; if prefix == 1 { return effect operation(prefix); } return 0;",
         "requires a top-level"},
        {"abort(k); return hidden;",
         "let hidden = 1; let answer = effect operation(hidden); return answer;",
         "outside the handler scope"},
        {"abort(k); return arg;",
         "let value = 2; let answer = effect operation(value); return answer;",
         "must not shadow"},
        {"abort(k); return arg;",
         "let preloan = borrow value; let answer = effect operation(1); return answer;",
         "cannot stay live at the effect request"},
        {"abort(k); return arg;",
         "let fresh = new State(9); free fresh; let answer = effect operation(1); return answer;",
         "capture after free"},
        {"abort(k); return arg;",
         "let first = new State(9); let second = new State(10); let answer = effect operation(1); return answer;",
         "at most one affine capture"},
        {"abort(k); return arg;",
         "let answer = effect operation(1); return answer + *loan;", "capture of borrowed binding 'loan'"},
        {"abort(k); return arg;",
         "let answer = effect operation(1); return answer + left.marker + right.marker;",
         "at most one affine capture"},
        {"abort(k); return arg;",
         "let answer = effect operation(1); return answer + left.marker;",
         "while an overlapping place is borrowed"},
        {"abort(k); return arg;",
         "let answer = effect operation(1); return answer + heap_value;",
         "unsupported capture 'heap_value'"},
        {"let thunk = resume(k, arg); return thunk();",
         "let answer = effect operation(1); if answer == 0 { return answer; }",
         "on every path"},
    };
    for (const auto& item : cases) {
        const std::string source = R"luna(
struct State { marker: i32; }
fn operation(x: i32) -> i32 { return x; }
fn other(x: i32) -> i32 { return x; }
fn main() -> i32 {
    let value = 42;
    let loan = borrow value;
    let left = new State(13);
    let left_loan = borrow left;
    let right = new State(15);
    let heap_value = new i32(7);
    return with handler operation(arg, k) -> i32 {
)luna" + std::string(item.handler) + "} { " + item.computation + " }; }";
        auto invalid = AnalysisSnapshot::analyzeSource(source, "invalid_inline_handler.luna");
        if (invalid.success() ||
            std::none_of(invalid.errors().begin(), invalid.errors().end(),
                [&](const auto& error) { return error.message.find(item.diagnostic) != std::string::npos; })) {
            std::cerr << "expected " << item.diagnostic << '\n';
            for (const auto& error : invalid.errors()) std::cerr << diagnostic::render(error) << '\n';
            return false;
        }
    }
    return true;
}

bool checkEffectForwardingRejections() {
    using luna::tooling::AnalysisSnapshot;
    const std::pair<const char*, const char*> cases[] = {
        {"fn forward(x: i32) -> i32 needs [read] { return forward(x); }",
         "cyclic effect forwarding"},
        {"fn forward(x: i32) -> i32 needs [read] { let y = effect read(x); return y + 1; }",
         "only private, single-return functions"},
        {"fn forward(x: i32) -> i32 needs [read] { return effect read(x + 1); }",
         "tail arguments must forward parameters"},
        {"fn forward(x: i32) -> i32 needs [read, other] { return effect read(x); }",
         "must require exactly the handled operation"},
        {"export fn forward(x: i32) -> i32 needs [read] { return effect read(x); }",
         "only private, single-return functions"},
    };
    for (const auto& [declaration, expected] : cases) {
        const std::string source = R"luna(
module forwarding;
fn read(x: i32) -> i32 { return x; }
fn other(x: i32) -> i32 { return x; }
fn main() -> i32 {
    return with handler read(x, k) -> i32 {
        abort(k);
        return x;
    } {
        let answer = forwarding::forward(1);
        return answer;
    };
}
)luna" + std::string(declaration);
        auto invalid = AnalysisSnapshot::analyzeSource(source, "invalid_forwarding.luna");
        const auto hasExpectedError = [message = expected](const auto& error) {
            return error.message.find(message) != std::string::npos;
        };
        if (invalid.success() ||
            std::none_of(invalid.errors().begin(), invalid.errors().end(), hasExpectedError)) {
            std::cerr << "expected " << expected << '\n';
            for (const auto& error : invalid.errors()) std::cerr << diagnostic::render(error) << '\n';
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    if (!expect(argc == 2, "expected the Luna source directory")) return 1;

    Lexer predefinedLexer("i32 i64 f32 f64 bool string RuntimeFragmentRef");
    const auto predefinedTokens = predefinedLexer.tokenize();
    if (!expect(predefinedLexer.errors().empty(),
                "predefined type names failed lexing") ||
        !expect(predefinedTokens.size() == 8,
                "predefined type token inventory is incorrect") ||
        !expect(std::all_of(
                    predefinedTokens.begin(), predefinedTokens.end() - 1,
                    [](const Token& token) {
                        return token.kind == TokenKind::Identifier;
                    }),
                "predefined type names are still lexer keywords"))
        return 16;

    const std::array<std::pair<const char*, TypePtr>, 18> atomicTypes = {{
        {"i8", TyI8}, {"i16", TyI16}, {"i32", TyI32}, {"i64", TyI64},
        {"u8", TyU8}, {"u16", TyU16}, {"u32", TyU32}, {"u64", TyU64},
        {"usize", TyUSize}, {"isize", TyISize}, {"f32", TyF32},
        {"f64", TyF64}, {"bool", TyBool}, {"string", TyString},
        {"cstr", TyCStr}, {"unit", TyUnit}, {"never", TyNever},
        {"event", TyEvent},
    }};
    SymbolTable predefinedSymbols;
    for (const auto& [name, expected] : atomicTypes) {
        if (!expect(findPredefinedAtomicType(name) == expected,
                    "predefined atomic type did not retain singleton identity") ||
            !expect(predefinedSymbols.lookupType(name) == expected,
                    "symbol table omitted a predefined atomic type"))
            return 17;
    }
    if (!expect(predefinedTypes().size() == 28,
                "predefined type registry inventory is incorrect") ||
        !expect(!predefinedSymbols.defineType("i32", Type::makeStruct("i32")),
                "predefined atomic binding was overwritten") ||
        !expect(!predefinedSymbols.defineType("raw", Type::makeStruct("raw")) &&
                    !predefinedSymbols.defineType("RuntimeFragmentRef",
                        Type::makeStruct("RuntimeFragmentRef")),
                "predefined constructor binding was overwritten") ||
        !expect(predefinedSymbols.lookupType("i32") == TyI32,
                "failed overwrite changed predefined atomic identity"))
        return 18;

    NamedTypeAST i32Type("i32");
    std::unordered_map<std::string, TypePtr> invalidShadow = {
        {"i32", Type::makeStruct("shadowed-i32")},
    };
    NamedTypeAST rawType("raw");
    rawType.typeArgs.push_back(std::make_unique<NamedTypeAST>("i32"));
    const auto resolvedRaw = resolveType(&rawType, invalidShadow);
    if (!expect(resolveType(&i32Type, invalidShadow) == TyI32,
                "generic binding shadowed a predefined atomic type") ||
        !expect(resolvedRaw && resolvedRaw->kind == TypeKind::RawPointer &&
                    resolvedRaw->inner == TyI32,
                "standalone resolver bypassed predefined formation rules"))
        return 20;

    auto predefinedCollision = luna::tooling::AnalysisSnapshot::analyzeSource(
        "struct i32 { value: i32; }\n"
        "fn identity<i64>(value: i64) -> i64 { return value; }\n",
        "file:///workspace/predefined_collision.luna");
    const auto hasPredefinedDiagnostic = [&](const std::string& fragment) {
        return std::any_of(
            predefinedCollision.errors().begin(),
            predefinedCollision.errors().end(),
            [&](const auto& error) {
                return error.code == "SEM0004" &&
                    error.message.find(fragment) != std::string::npos;
            });
    };
    if (!expect(!predefinedCollision.success(),
                "predefined type collision was accepted") ||
        !expect(hasPredefinedDiagnostic("cannot redefine predefined type 'i32'"),
                "predefined declaration collision diagnostic is missing") ||
        !expect(hasPredefinedDiagnostic("type parameter 'i64' conflicts"),
                "predefined type-parameter collision diagnostic is missing"))
        return 19;

    auto valueNamespace = luna::tooling::AnalysisSnapshot::analyzeSource(
        "fn i32() -> i32 { return 32; }\n"
        "fn main() -> i32 { return i32(); }\n",
        "file:///workspace/predefined_value_name.luna");
    if (!expect(valueNamespace.success(),
                "predefined type name was incorrectly reserved in the value namespace"))
        return 21;

    auto sourceRef = luna::tooling::AnalysisSnapshot::analyzeSource(
        "slot checkpoint(value: i32);\n"
        "fn observe(selected: RuntimeFragmentRef<checkpoint>) -> unit {}\n",
        "file:///workspace/runtime_ref_type.luna");
    if (!sourceRef.success())
        for (const auto& diagnostic : sourceRef.errors())
            std::cerr << diagnostic.message << '\n';
    if (!expect(sourceRef.success(),
                "valid nominal Slot Ref source type failed semantic analysis") ||
        !expect(sourceRef.program() && sourceRef.program()->declarations.size() == 2,
                "source Ref declaration inventory changed"))
        return 22;
    const auto* selectedFunction = dynamic_cast<const FunctionDecl*>(
        sourceRef.program()->declarations[1].get());
    const auto* selectedSlot = dynamic_cast<const SlotDecl*>(
        sourceRef.program()->declarations[0].get());
    if (!expect(selectedFunction && selectedSlot &&
                    selectedFunction->params.size() == 1 &&
                    selectedFunction->params[0].inferredType &&
                    selectedFunction->params[0].inferredType->kind ==
                        TypeKind::RuntimeFragmentRef &&
                    selectedFunction->params[0].inferredType->inner ==
                        selectedSlot->structuralType &&
                    selectedFunction->params[0].relation ==
                        luna::ownership::Relation::SharedBorrow,
                "source Ref lost its exact nominal Slot or default borrow"))
        return 23;
    for (const auto& source : {
        "slot checkpoint(value: i32);\n"
        "enum DirectRefChoice { Empty; Item(RuntimeFragmentRef<checkpoint>); }\n",
        "enum DirectRefChoice { Empty; Item(RuntimeFragmentRef<checkpoint>); }\n"
        "slot checkpoint(value: i32);\n",
    }) {
        auto direct = luna::tooling::AnalysisSnapshot::analyzeSource(
            source, "file:///workspace/direct_runtime_ref_enum.luna");
        if (!direct.success())
            for (const auto& diagnostic : direct.errors())
                std::cerr << diagnostic.message << '\n';
        const EnumDecl* choice = nullptr;
        const SlotDecl* checkpoint = nullptr;
        if (direct.program())
            for (const auto& declaration : direct.program()->declarations) {
                if (auto* item = dynamic_cast<const EnumDecl*>(declaration.get()))
                    choice = item;
                if (auto* item = dynamic_cast<const SlotDecl*>(declaration.get()))
                    checkpoint = item;
            }
        if (!expect(direct.success() && choice && checkpoint &&
                        choice->variants.size() == 2 &&
                        choice->variants[1].inferredFields.size() == 1 &&
                        choice->variants[1].inferredFields[0] &&
                        choice->variants[1].inferredFields[0]->kind ==
                            TypeKind::RuntimeFragmentRef &&
                        choice->variants[1].inferredFields[0]->inner ==
                            checkpoint->structuralType &&
                        checkpoint->structuralType->paramTypes.size() == 1 &&
                        checkpoint->structuralType->paramTypes[0] == TyI32,
                    "direct Ref enum lost its completed exact Slot contract"))
            return 48;
    }
    for (const auto& source : {
        "enum DirectRefChoice { Item(RuntimeFragmentRef<checkpoint>); }\n"
        "slot checkpoint(value: string);\n",
        "enum DirectRefChoice { Item(RuntimeFragmentRef<checkpoint>); }\n"
        "slot checkpoint(value: DirectRefChoice);\n",
    }) {
        auto invalidDirect = luna::tooling::AnalysisSnapshot::analyzeSource(
            source, "file:///workspace/invalid_direct_runtime_ref_enum.luna");
        if (!expect(!invalidDirect.success() &&
                        std::any_of(invalidDirect.errors().begin(),
                            invalidDirect.errors().end(), [](const auto& diagnostic) {
                                return diagnostic.message.find(
                                    "RuntimeFragmentRef requires") !=
                                    std::string::npos;
                            }),
                    "direct Ref enum accepted an incomplete Slot contract"))
            return 49;
    }
    for (const auto& source : {
        "fn wrong(selected: RuntimeFragmentRef<i32>) -> unit {}\n",
        "fn missing(selected: RuntimeFragmentRef) -> unit {}\n",
        "slot checkpoint(); fn extra(selected: RuntimeFragmentRef<checkpoint, checkpoint>) -> unit {}\n",
    }) {
        auto rejected = luna::tooling::AnalysisSnapshot::analyzeSource(
            source, "file:///workspace/runtime_ref_invalid.luna");
        if (!expect(!rejected.success() &&
                        std::any_of(rejected.errors().begin(), rejected.errors().end(),
                            [](const auto& diagnostic) {
                                return diagnostic.message.find("RuntimeFragmentRef") !=
                                    std::string::npos;
                            }),
                    "invalid source Ref target/arity was not diagnosed"))
            return 24;
    }

    auto refApply = luna::tooling::AnalysisSnapshot::analyzeSource(
        "export slot checkpoint(value: i32);\n"
        "runtime fn host_entry(selected: RuntimeFragmentRef<checkpoint>) {\n"
        "  apply selected { checkpoint(1) {} }\n"
        "  apply selected { checkpoint(2) {} }\n"
        "}\n",
        "file:///workspace/runtime_ref_apply.luna");
    if (!refApply.success())
        for (const auto& diagnostic : refApply.errors())
            std::cerr << diagnostic.message << '\n';
    const auto* hostEntry = refApply.program() &&
        refApply.program()->declarations.size() == 2
        ? dynamic_cast<const FunctionDecl*>(
              refApply.program()->declarations[1].get()) : nullptr;
    const auto* firstApply = hostEntry && hostEntry->body &&
        hostEntry->body->stmts.size() >= 2
        ? dynamic_cast<const ApplyStmt*>(hostEntry->body->stmts[0].get())
        : nullptr;
    const auto* secondApply = hostEntry && hostEntry->body &&
        hostEntry->body->stmts.size() >= 2
        ? dynamic_cast<const ApplyStmt*>(hostEntry->body->stmts[1].get())
        : nullptr;
    if (!expect(refApply.success() && firstApply && secondApply &&
                    firstApply->runtimeRefOperand &&
                    secondApply->runtimeRefOperand &&
                    firstApply->slotName == "checkpoint" &&
                    secondApply->slotName == "checkpoint" &&
                    firstApply->resolvedFragmentName.empty(),
                "repeated source Ref apply lost lexical nominal resolution"))
        return 25;
    auto maskedApply = luna::tooling::AnalysisSnapshot::analyzeSource(
        "export slot checkpoint(value: i32);\n"
        "export fragment trace(value) for checkpoint { resume; }\n"
        "runtime fn host_entry(selected: RuntimeFragmentRef<checkpoint>) {\n"
        "  apply trace { apply selected { checkpoint(1) {} } }\n"
        "}\n",
        "file:///workspace/runtime_ref_apply_shadow.luna");
    const auto* maskedHost = maskedApply.program() &&
        maskedApply.program()->declarations.size() == 3
        ? dynamic_cast<const FunctionDecl*>(
              maskedApply.program()->declarations[2].get()) : nullptr;
    const auto* outerApply = maskedHost && maskedHost->body &&
        !maskedHost->body->stmts.empty()
        ? dynamic_cast<const ApplyStmt*>(maskedHost->body->stmts[0].get())
        : nullptr;
    const auto* innerApply = outerApply && outerApply->body &&
        !outerApply->body->stmts.empty()
        ? dynamic_cast<const ApplyStmt*>(outerApply->body->stmts[0].get())
        : nullptr;
    const auto* innerSlot = innerApply && innerApply->body &&
        !innerApply->body->stmts.empty()
        ? dynamic_cast<const SlotInvokeStmt*>(innerApply->body->stmts[0].get())
        : nullptr;
    if (!expect(maskedApply.success() && outerApply && innerApply && innerSlot &&
                    !outerApply->runtimeRefOperand &&
                    innerApply->runtimeRefOperand &&
                    innerSlot->resolvedFragmentName.empty(),
                "Ref apply failed to mask an outer static Fragment"))
        return 26;
    auto nestedBorrow = luna::tooling::AnalysisSnapshot::analyzeSource(
        "export slot checkpoint();\n"
        "runtime fn transfer_after_apply("
        "selected: affine RuntimeFragmentRef<checkpoint>) "
        "-> affine RuntimeFragmentRef<checkpoint> {\n"
        "  apply selected { apply selected { checkpoint() {} } }\n"
        "  return selected;\n"
        "}\n",
        "file:///workspace/runtime_ref_nested_borrow.luna");
    if (!nestedBorrow.success())
        for (const auto& diagnostic : nestedBorrow.errors())
            std::cerr << diagnostic.message << '\n';
    if (!expect(nestedBorrow.success(),
                "nested Ref apply did not release loans before owning return"))
        return 27;
    const std::array<const char*, 3> invalidRefApplies = {
        "export slot checkpoint(value: i32); "
        "runtime fn bad(selected: RuntimeFragmentRef<checkpoint>) "
        "{ apply selected[1] { checkpoint(1) {} } }",
        "slot checkpoint(value: i32); "
        "runtime fn bad(selected: RuntimeFragmentRef<checkpoint>) "
        "{ apply selected { checkpoint(1) {} } }",
        "export slot checkpoint(value: i32); "
        "runtime fn bad(selected: affine RuntimeFragmentRef<checkpoint>) "
        "{ apply selected { let moved = move selected; checkpoint(1) {} } }",
    };
    const std::array<const char*, 3> expectedRefApplyErrors = {
        "does not accept environment arguments",
        "requires its exact exported Slot",
        "borrow",
    };
    for (size_t index = 0; index < invalidRefApplies.size(); ++index) {
        auto rejected = luna::tooling::AnalysisSnapshot::analyzeSource(
            invalidRefApplies[index],
            "file:///workspace/runtime_ref_apply_invalid.luna");
        const bool diagnosed = std::any_of(
            rejected.errors().begin(), rejected.errors().end(),
            [&](const auto& diagnostic) {
                return diagnostic.message.find(expectedRefApplyErrors[index]) !=
                    std::string::npos;
            });
        if (!expect(!rejected.success() && diagnosed,
                    "invalid source Ref apply passed semantic/ownership analysis"))
            return 28;
    }
    auto escapedBorrow = luna::tooling::AnalysisSnapshot::analyzeSource(
        "export slot checkpoint();\n"
        "runtime fn bad(selected: affine RuntimeFragmentRef<checkpoint>) "
        "-> affine RuntimeFragmentRef<checkpoint> {\n"
        "  apply selected { return selected; }\n"
        "}\n",
        "file:///workspace/runtime_ref_borrow_escape.luna");
    if (!expect(!escapedBorrow.success() &&
                    std::any_of(escapedBorrow.errors().begin(),
                                escapedBorrow.errors().end(),
                                [](const auto& diagnostic) {
                                    return diagnostic.message.find("borrow") !=
                                        std::string::npos;
                                }),
                "Ref owner escaped from its active apply loan"))
        return 29;

    const std::string validSource =
        "package org.luna.test;\n"
        "module api;\n"
        "export fn add(value: i32) -> i32 { return value + 1; }\n"
        "fn main() -> i32 { return add(41); }\n";
    auto valid = luna::tooling::AnalysisSnapshot::analyzeSource(
        validSource,
        "file:///workspace/main.luna");
    if (!expect(valid.success(), "valid in-memory analysis failed") ||
        !expect(valid.program() != nullptr, "valid typed AST was not retained") ||
        !expect(valid.symbolTable() != nullptr,
                "valid symbol table was not retained") ||
        !expect(valid.program()->declarations.size() == 2,
                "valid declaration inventory is incorrect") ||
        !expect(!valid.symbolTable()->visibleSymbols().empty(),
                "valid visible symbol inventory is empty") ||
        !expect(valid.symbolIndex().declarations().size() == 2,
                "valid indexed declaration count is incorrect") ||
        !expect(valid.symbolIndex().findByName("add").size() == 1,
                "function name lookup is incorrect") ||
        !expect(valid.symbolIndex().findByName("add").front()->signature ==
                    "fn add(value: i32) -> i32",
                "typed function signature is incorrect") ||
        !expect(valid.symbolIndex().findByName("add").front()->packageId ==
                    "org.luna.test" &&
                    valid.symbolIndex().findByName("add").front()->modulePath ==
                    "api" &&
                    valid.symbolIndex().findByName("add").front()->exported,
                "package/module/export symbol metadata is incorrect") ||
        !expect(valid.symbolIndex().findByName("add").front()->selection.line ==
                    3 &&
                    valid.symbolIndex().findByName("add").front()->selection.column ==
                    11 &&
                    valid.symbolIndex().findByName("add").front()->selection.byteLength ==
                    3,
                "source-name selection is incorrect") ||
        !expect(valid.symbolIndex().findById(
                    valid.symbolIndex().findByName("add").front()->id) != nullptr,
                "stable symbol ID lookup failed") ||
        !expect(valid.symbolIndex().inDocument(
                    "file:///workspace/main.luna").size() == 2,
                "document symbol lookup is incorrect") ||
        !expect(valid.referenceIndex().references().size() == 1,
                "resolved reference inventory is incorrect") ||
        !expect(valid.referenceIndex().references().front().targetId ==
                    valid.symbolIndex().findByName("add").front()->id &&
                    valid.referenceIndex().references().front().source.line == 4 &&
                    valid.referenceIndex().references().front().source.column == 27 &&
                    valid.referenceIndex().references().front().source.byteLength == 3,
                "direct call did not resolve to the add Symbol ID") ||
        !expect(valid.referenceIndex().inDocument(
                    "file:///workspace/main.luna").size() == 1,
                "document reference lookup is incorrect") ||
        !expect(valid.packageGraph().sourceUnits.size() == 1,
                "in-memory source unit was not recorded"))
        return 2;

    auto repeated = luna::tooling::AnalysisSnapshot::analyzeSource(
        validSource, "file:///workspace/main.luna");
    if (!expect(repeated.success(), "repeated in-memory analysis failed") ||
        !expect(repeated.symbolIndex().findByName("add").size() == 1 &&
                    repeated.symbolIndex().findByName("add").front()->id ==
                    valid.symbolIndex().findByName("add").front()->id,
                "Symbol ID changed across equivalent snapshots"))
        return 3;

    const std::string namedTypeSource =
        "package org.luna.test;\n"
        "module api;\n"
        "struct Box { value: i32; }\n"
        "fn keep(affine value: Box) -> affine Box { return value; }\n";
    auto namedTypes = luna::tooling::AnalysisSnapshot::analyzeSource(
        namedTypeSource, "file:///workspace/types.luna");
    const auto boxes = namedTypes.symbolIndex().findByName("Box");
    if (!expect(namedTypes.success(), "named type analysis failed") ||
        !expect(boxes.size() == 1 &&
                    boxes.front()->kind ==
                        luna::tooling::IndexedSymbolKind::Struct,
                "named struct was not indexed") ||
        !expect(namedTypes.referenceIndex().references().size() == 2,
                "named type reference inventory is incorrect") ||
        !expect(std::all_of(
                    namedTypes.referenceIndex().references().begin(),
                    namedTypes.referenceIndex().references().end(),
                    [&](const auto& reference) {
                        return reference.targetId == boxes.front()->id &&
                            reference.source.line == 4 &&
                            reference.source.byteLength == 3;
                    }),
                "named type did not resolve to the struct Symbol ID") ||
        !expect(namedTypes.referenceIndex().references()[0].source.column == 23 &&
                    namedTypes.referenceIndex().references()[1].source.column == 38,
                "named type source spans are not exact"))
        return 12;

    const std::string memberSource =
        "package org.luna.test;\n"
        "module api;\n"
        "struct Box { value: i32; }\n"
        "enum Choice { Some(i32); None; }\n"
        "fn read(box: Box) -> i32 { return box.value; }\n"
        "fn choose() -> i32 {\n"
        "  let choice = Choice::Some(1);\n"
        "  match choice {\n"
        "    Choice::Some(value) => { return value; },\n"
        "    Choice::None => { return 0; }\n"
        "  }\n"
        "}\n";
    auto members = luna::tooling::AnalysisSnapshot::analyzeSource(
        memberSource, "file:///workspace/members.luna");
    const auto fields = members.symbolIndex().findByName("value");
    const auto someVariants = members.symbolIndex().findByName("Some");
    const auto noneVariants = members.symbolIndex().findByName("None");
    const auto choices = members.symbolIndex().findByName("Choice");
    const auto countReferences = [&](const luna::tooling::IndexedSymbol* symbol) {
        return std::count_if(
            members.referenceIndex().references().begin(),
            members.referenceIndex().references().end(),
            [&](const auto& reference) {
                return symbol && reference.targetId == symbol->id;
            });
    };
    if (!expect(members.success(), "member reference analysis failed") ||
        !expect(fields.size() == 1 &&
                    fields.front()->kind ==
                        luna::tooling::IndexedSymbolKind::Field &&
                    fields.front()->selection.line == 3 &&
                    fields.front()->selection.column == 14,
                "struct field declaration was not indexed exactly") ||
        !expect(someVariants.size() == 1 && noneVariants.size() == 1 &&
                    someVariants.front()->kind ==
                        luna::tooling::IndexedSymbolKind::EnumVariant &&
                    someVariants.front()->signature == "Some(i32)" &&
                    noneVariants.front()->signature == "None()",
                "enum variant declarations were not indexed") ||
        !expect(countReferences(fields.front()) == 1,
                "field access did not resolve to its field Symbol ID") ||
        !expect(countReferences(someVariants.front()) == 2 &&
                    countReferences(noneVariants.front()) == 1,
                "enum construction/match references are incomplete") ||
        !expect(choices.size() == 1 &&
                    countReferences(choices.front()) == 3,
                "enum owner references are incomplete"))
        return 14;

    const std::string methodSource =
        "package org.luna.test;\n"
        "module api;\n"
        "trait Transform {\n"
        "    fn transform(value: i32) -> i32;\n"
        "}\n"
        "impl Transform for i32 {\n"
        "    fn transform(value: i32) -> i32 { return value + 2; }\n"
        "}\n"
        "fn main() -> i32 {\n"
        "    return 8.transform();\n"
        "}\n";
    auto methodCall = luna::tooling::AnalysisSnapshot::analyzeSource(
        methodSource, "file:///workspace/method.luna");
    const auto methods = methodCall.symbolIndex().findByName("transform");
    const auto traits = methodCall.symbolIndex().findByName("Transform");
    const auto methodReference = std::find_if(
        methodCall.referenceIndex().references().begin(),
        methodCall.referenceIndex().references().end(),
        [&](const auto& reference) {
            return !methods.empty() && reference.targetId == methods.front()->id;
        });
    const auto traitReference = std::find_if(
        methodCall.referenceIndex().references().begin(),
        methodCall.referenceIndex().references().end(),
        [&](const auto& reference) {
            return !traits.empty() && reference.targetId == traits.front()->id;
        });
    if (!expect(methodCall.success(), "trait method analysis failed") ||
        !expect(methods.size() == 1 &&
                    methods.front()->kind ==
                        luna::tooling::IndexedSymbolKind::Method,
                "implemented method was not indexed") ||
        !expect(traits.size() == 1,
                "trait declaration was not indexed") ||
        !expect(methodReference != methodCall.referenceIndex().references().end() &&
                    methodReference->source.line == 10 &&
                    methodReference->source.column == 14 &&
                    methodReference->source.byteLength == 9,
                "member call did not resolve to the method Symbol ID") ||
        !expect(traitReference != methodCall.referenceIndex().references().end() &&
                    traitReference->source.line == 6 &&
                    traitReference->source.column == 6 &&
                    traitReference->source.byteLength == 9,
                "impl trait did not resolve to the trait Symbol ID"))
        return 10;

    auto semanticFailure = luna::tooling::AnalysisSnapshot::analyzeSource(
        "fn main() -> i32 { return missing; }\n",
        "file:///workspace/semantic_error.luna");
    if (!expect(!semanticFailure.success(),
                "semantic failure was accepted") ||
        !expect(semanticFailure.program() != nullptr,
                "typed AST was discarded after semantic failure") ||
        !expect(semanticFailure.symbolTable() != nullptr,
                "partial symbol table was discarded after semantic failure") ||
        !expect(semanticFailure.symbolIndex().findByName("main").size() == 1,
                "semantic failure discarded its declaration index") ||
        !expect(!semanticFailure.errors().empty() &&
                    semanticFailure.errors().front().code == "SEM0001",
                "semantic diagnostic was not retained"))
        return 4;

    // Publication is an independent executable boundary: ownership validity
    // cannot depend on whether this package happens to apply the candidate.
    const std::array<std::pair<const char*, const char*>, 5> invalidHandlers = {{
        {"let temporary = gpu_alloc_i32(1);",
         "Linear variable 'temporary' was not consumed"},
        {"let temporary = gpu_alloc_i32(1); resume; return;",
         "must be consumed before returning from the fragment"},
        {"let temporary = new i32(1); free temporary; free temporary;",
         "after free of 'temporary'"},
        {"let temporary = new i32(1); let view = borrow temporary; free temporary;",
         "while an overlapping place is borrowed"},
        {"linear let temporary = new i32(1); if true { free temporary; }",
         "consumed on only some paths"},
    }};
    for (const auto& handler : invalidHandlers) {
        const auto* body = handler.first;
        const auto* diagnostic = handler.second;
        for (const bool applied : {false, true}) {
            const std::string source =
                std::string("export slot hook();\n") +
                "export fragment candidate() for hook {\n" + body + "\n}\n" +
                "fn main() -> i32 {\n" +
                (applied ? "apply candidate { hook() {} }\n" : "") +
                "return 0;\n}\n";
            auto published = luna::tooling::AnalysisSnapshot::analyzeSource(
                source, "file:///workspace/published_ownership.luna");
            if (!expect(!published.success(),
                        "invalid published handler passed ownership checking") ||
                !expect(std::any_of(
                            published.errors().begin(), published.errors().end(),
                            [&](const auto& error) {
                                return error.code.find("OWN") == 0 &&
                                    error.message.find(diagnostic) != std::string::npos;
                            }),
                        "published handler lost its ownership diagnostic"))
                return 21;
        }
    }

    auto shadowed = luna::tooling::AnalysisSnapshot::analyzeSource(
        "fn target() -> i32 { return 1; }\n"
        "fn main() -> i32 {\n"
        "  let target = fn() -> i32 { return 2; };\n"
        "  return target();\n"
        "}\n",
        "file:///workspace/shadowed.luna");
    if (!expect(shadowed.success(), "shadowing analysis failed") ||
        !expect(shadowed.referenceIndex().references().empty(),
                "local closure call was attributed to a shadowed declaration"))
        return 5;

    auto parseFailure = luna::tooling::AnalysisSnapshot::analyzeSource(
        "fn main( -> i32 { return 0; }\n",
        "file:///workspace/parse_error.luna");
    if (!expect(!parseFailure.success(), "parse failure was accepted") ||
        !expect(parseFailure.program() != nullptr,
                "recoverable parse AST was not retained") ||
        !expect(parseFailure.symbolTable() == nullptr,
                "parse failure unexpectedly exposed semantic state") ||
        !expect(parseFailure.errorStage() == "parser",
                "parse failure stage is incorrect"))
        return 6;

    const std::string minimalPath =
        std::string(argv[1]) + "/examples/minimal.luna";
    auto pathSnapshot =
        luna::tooling::AnalysisSnapshot::analyzePath(minimalPath);
    if (!expect(pathSnapshot.success(), "path analysis failed") ||
        !expect(pathSnapshot.packageGraph().sourceUnits.size() == 1,
                "path package graph is missing its source unit") ||
        !expect(pathSnapshot.program() != nullptr &&
                    !pathSnapshot.program()->sourceFiles.empty(),
                "path analysis did not retain source-file provenance"))
        return 7;

    const std::string manifestKindPath =
        std::string(argv[1]) +
        "/tests/fixtures/packages/package_kind_application";
    auto manifestKind =
        luna::tooling::AnalysisSnapshot::analyzePath(manifestKindPath);
    if (!expect(manifestKind.success(), "manifest-kind analysis failed") ||
        !expect(manifestKind.packageManifest().kind ==
                    PackageKind::Application,
                "analysis snapshot did not retain package kind") ||
        !expect(manifestKind.packageManifest().hostImports.size() == 1 &&
                    manifestKind.packageManifest().hostImports.at("puts") ==
                        "org.luna.host.console.write" &&
                    manifestKind.program()->hostImports.size() == 1,
                "analysis snapshot did not retain typed host-import policy") ||
        !expect(!manifestKind.packageRootPath().empty(),
                "analysis snapshot did not retain package root"))
        return 15;

    const std::string multiModulePath =
        std::string(argv[1]) + "/tests/fixtures/packages/module_headers";
    auto multiModule =
        luna::tooling::AnalysisSnapshot::analyzePath(multiModulePath);
    const auto answers = multiModule.symbolIndex().findByName("answer");
    if (!expect(multiModule.success(), "multi-module path analysis failed") ||
        !expect(answers.size() == 1,
                "multi-module declaration index is incorrect") ||
        !expect(multiModule.referenceIndex().references().size() == 1 &&
                    multiModule.referenceIndex().references().front().targetId ==
                        answers.front()->id &&
                    multiModule.referenceIndex().references().front().source.path.find(
                        "02_main.luna") != std::string::npos,
                "cross-file call did not resolve to its declaration Symbol ID"))
        return 8;

    if (!checkEffectRequests(multiModulePath) || !checkInlineEffectRejections() ||
        !checkEffectForwardingRejections())
        return 1;

    const std::string methodPackagePath =
        std::string(argv[1]) + "/tests/fixtures/packages/method_references";
    auto methodPackage =
        luna::tooling::AnalysisSnapshot::analyzePath(methodPackagePath);
    const auto packageMethods =
        methodPackage.symbolIndex().findByName("increment");
    const auto counters = methodPackage.symbolIndex().findByName("Counter");
    const luna::tooling::IndexedSymbol* implementedMethod = nullptr;
    for (const auto* symbol : packageMethods) {
        if (symbol->kind == luna::tooling::IndexedSymbolKind::Method)
            implementedMethod = symbol;
    }
    const auto packageMethodReference = std::find_if(
        methodPackage.referenceIndex().references().begin(),
        methodPackage.referenceIndex().references().end(),
        [&](const auto& reference) {
            return implementedMethod && reference.targetId == implementedMethod->id;
        });
    const auto crossFileTypeReferences = std::count_if(
        methodPackage.referenceIndex().references().begin(),
        methodPackage.referenceIndex().references().end(),
        [&](const auto& reference) {
            return counters.size() == 1 &&
                reference.targetId == counters.front()->id &&
                reference.source.path.find("02_main.luna") != std::string::npos;
        });
    if (!expect(methodPackage.success(),
                "cross-file trait method analysis failed") ||
        !expect(packageMethods.size() == 2 && implementedMethod != nullptr,
                "method/function name collision was not indexed") ||
        !expect(packageMethodReference !=
                    methodPackage.referenceIndex().references().end() &&
                    packageMethodReference->source.path.find(
                        "02_main.luna") != std::string::npos,
                "cross-file member call resolved by name instead of method identity") ||
        !expect(counters.size() == 1 && crossFileTypeReferences == 2,
                "qualified cross-file type did not resolve to its Symbol ID"))
        return 11;

    const std::string memberPackagePath =
        std::string(argv[1]) + "/tests/fixtures/packages/member_references";
    const std::string memberMainPath = memberPackagePath + "/02_main.luna";
    const std::string memberOverlay =
        "package org.luna.member_references;\n"
        "module application;\n"
        "// unsaved moon: 月\n"
        "fn read(box: models::Box) -> i32 { return box.value; }\n"
        "fn choose() -> i32 {\n"
        "  let choice = models::Choice::Some(1);\n"
        "  match choice {\n"
        "    models::Choice::Some(value) => { return value; },\n"
        "    models::Choice::None => { return 0; }\n"
        "  }\n"
        "}\n";
    auto memberPackage =
        luna::tooling::AnalysisSnapshot::analyzePathWithOverlay(
            memberPackagePath, memberMainPath, memberOverlay);
    const auto packageFields = memberPackage.symbolIndex().findByName("value");
    const auto packageVariants = memberPackage.symbolIndex().findByName("Some");
    const luna::tooling::IndexedSymbol* boxField = nullptr;
    const luna::tooling::IndexedSymbol* choiceSome = nullptr;
    for (const auto* symbol : packageFields)
        if (symbol->qualifiedName.find("Box::value") != std::string::npos &&
            symbol->qualifiedName.find("OtherBox") == std::string::npos)
            boxField = symbol;
    for (const auto* symbol : packageVariants)
        if (symbol->qualifiedName.find("Choice::Some") != std::string::npos &&
            symbol->qualifiedName.find("OtherChoice") == std::string::npos)
            choiceSome = symbol;
    const auto packageReferenceCount =
        [&](const luna::tooling::IndexedSymbol* symbol) {
            return std::count_if(
                memberPackage.referenceIndex().references().begin(),
                memberPackage.referenceIndex().references().end(),
                [&](const auto& reference) {
                    return symbol && reference.targetId == symbol->id;
                });
        };
    if (!expect(memberPackage.success(),
                "cross-file member overlay analysis failed") ||
        !expect(packageFields.size() == 2 && boxField != nullptr,
                "same-named fields lost their parent identity") ||
        !expect(packageVariants.size() == 2 && choiceSome != nullptr,
                "same-named variants lost their parent identity") ||
        !expect(packageReferenceCount(boxField) == 1 &&
                    packageReferenceCount(choiceSome) == 2,
                "cross-file member references resolved by source name") ||
        !expect(std::all_of(
                    memberPackage.referenceIndex().references().begin(),
                    memberPackage.referenceIndex().references().end(),
                    [&](const auto& reference) {
                        return reference.source.path != memberMainPath ||
                            reference.source.line >= 4;
                    }),
                "member overlay references used stale disk spans"))
        return 15;

    const std::string overlaidDocument = multiModulePath + "/02_main.luna";
    const std::string overlaySource =
        "package org.luna.module_headers;\n"
        "module application;\n"
        "using org.luna.std as std;\n"
        "fn unsaved_value() -> i32 { return 7; }\n"
        "fn main() -> i32 { return unsaved_value(); }\n";
    auto overlaid = luna::tooling::AnalysisSnapshot::analyzePathWithOverlay(
        multiModulePath, overlaidDocument, overlaySource);
    const auto unsavedValues =
        overlaid.symbolIndex().findByName("unsaved_value");
    if (!expect(overlaid.success(), "package overlay analysis failed") ||
        !expect(unsavedValues.size() == 1 &&
                    unsavedValues.front()->modulePath == "application",
                "overlay declaration lost its package/module identity") ||
        !expect(overlaid.referenceIndex().references().size() == 1 &&
                    overlaid.referenceIndex().references().front().targetId ==
                        unsavedValues.front()->id,
                "overlay call did not resolve against in-memory source"))
        return 9;

    const std::string overlaidMath = multiModulePath + "/01_math.luna";
    const std::string mathOverlaySource =
        "package org.luna.module_headers;\n"
        "module math::integer;\n"
        "using org.luna.std as std;\n"
        "// 月 multi-file declaration\n"
        "export fn moon_answer() -> i32 { return 42; }\n";
    const std::string mainOverlaySource =
        "package org.luna.module_headers;\n"
        "module application;\n"
        "using org.luna.std as std;\n"
        "fn main() -> i32 { return math::integer::moon_answer(); }\n";
    auto multiOverlaid = luna::tooling::AnalysisSnapshot::analyzePathWithOverlays(
        multiModulePath,
        {{overlaidMath, mathOverlaySource},
         {overlaidDocument, mainOverlaySource}});
    const auto moonAnswers =
        multiOverlaid.symbolIndex().findByName("moon_answer");
    if (!expect(multiOverlaid.success(),
                "multi-document package overlay analysis failed") ||
        !expect(moonAnswers.size() == 1 &&
                    moonAnswers.front()->selection.path.find("01_math.luna") !=
                        std::string::npos,
                "first overlay declaration was not analyzed") ||
        !expect(multiOverlaid.referenceIndex().references().size() == 1 &&
                    multiOverlaid.referenceIndex().references().front().targetId ==
                        moonAnswers.front()->id &&
                    multiOverlaid.referenceIndex().references().front().source.path.find(
                        "02_main.luna") != std::string::npos,
                "second overlay did not resolve against the first overlay"))
        return 13;

    return 0;
}
