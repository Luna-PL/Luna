#include "BodyAnalyzer.h"

#include "SemanticAnalysisSupport.h"

#include <algorithm>
#include <iterator>
#include <unordered_set>
#include <utility>

namespace {

template <class Node>
std::unique_ptr<Node> located(std::unique_ptr<Node> node, const ASTNode& source) {
    node->sourcePath = source.sourcePath;
    node->line = source.line;
    node->col = source.col;
    return node;
}

bool scalarEffectType(const TypePtr& type) {
    return type && (isNumericType(type) || type->kind == TypeKind::Bool) &&
           type->kind != TypeKind::InferenceVar;
}

bool allowedEffectAnswer(const TypePtr& type) {
    return scalarEffectType(type) ||
        (type && type->kind == TypeKind::Result && type->typeArgs.size() == 2 &&
         std::all_of(type->typeArgs.begin(), type->typeArgs.end(), scalarEffectType));
}

bool allowedEffectCapture(const TypePtr& type) {
    return scalarEffectType(type) ||
        (type && (type->kind == TypeKind::String ||
                  (type->kind == TypeKind::Struct && type->typeArgs.empty() &&
                   std::all_of(type->fields.begin(), type->fields.end(), [](const auto& field) {
                       return scalarEffectType(field.type);
                   }))));
}

} // namespace

TypePtr BodyAnalyzer::analyzeHandledEffect(HandledEffectExpr* expression) {
    if (mContext.mInKernel || mContext.mCurrentFragmentDecl || !mEffectFunction ||
        mEffectFunction->isConstexpr || mEffectFunction->isSelector ||
        !mEffectFunction->typeParams.empty() || !mEffectFunction->effectNeeds.empty() ||
        !mEffectFunction->abi.empty()) {
        mContext.error("inline effect handlers require an ordinary closed host function",
                       expression->line, expression->col);
        return TyUnknown;
    }

    auto& computation = expression->computation;
    const auto suspension = std::find_if(computation->stmts.begin(), computation->stmts.end(),
        [](const auto& statement) {
            const auto* binding = dynamic_cast<const LetStmt*>(statement.get());
            const auto* call = binding ? dynamic_cast<const CallExpr*>(binding->initializer.get()) : nullptr;
            return call && call->isEffectRequest;
        });
    auto* receivedBinding = suspension == computation->stmts.end()
        ? nullptr : static_cast<LetStmt*>(suspension->get());
    if (!receivedBinding || receivedBinding->typeAnnotation || receivedBinding->isConst ||
        receivedBinding->hasExplicitUsage || receivedBinding->hasInheritedUsage) {
        mContext.error("an inline handler requires a top-level 'let value = effect op(...)'",
                       expression->line, expression->col);
        return TyUnknown;
    }
    auto* request = static_cast<CallExpr*>(receivedBinding->initializer.get());

    std::vector<std::string> prefixBindings;
    std::unordered_set<std::string> prefixNames;
    for (auto statement = computation->stmts.begin(); statement != suspension; ++statement) {
        const auto* local = dynamic_cast<const LetStmt*>(statement->get());
        if (!local) continue;
        if (local->name == receivedBinding->name || mContext.lookupSymbol(local->name) ||
            !prefixNames.insert(local->name).second) {
            mContext.error("a pre-request computation binding must not shadow '" + local->name + "'",
                           local->line, local->col);
            return TyUnknown;
        }
        prefixBindings.push_back(local->name);
    }
    auto* requestName = dynamic_cast<IdentifierExpr*>(request->callee.get());
    auto* operation = mContext.resolveEffectOperation(*expression->operation);
    auto* requested = requestName ? mContext.resolveEffectOperation(*requestName) : nullptr;
    if (!operation || !requested) return TyUnknown;
    const auto operationKey = effectOperationKey(mContext.mProgram, operation);
    if (!(operationKey == effectOperationKey(mContext.mProgram, requested))) {
        mContext.error("effect request does not match the inline handler operation",
                       request->line, request->col);
        return TyUnknown;
    }
    if (request->args.size() != operation->params.size() ||
        expression->parameterNames.size() != operation->params.size()) {
        mContext.error("inline handler and request must match the operation parameter count",
                       expression->line, expression->col);
        return TyUnknown;
    }
    const auto resumeType = mContext.resolved(operation->inferredReturnType);
    if (!scalarEffectType(resumeType) || operation->returnUsage != luna::ownership::Usage::Copy ||
        std::any_of(operation->params.begin(), operation->params.end(), [this](const Param& param) {
            return !scalarEffectType(mContext.resolved(param.inferredType)) ||
                param.usage != luna::ownership::Usage::Copy ||
                param.relation != luna::ownership::Relation::Owned;
        })) {
        mContext.error("inline handler operations require Copy scalar parameters and resume values",
                       expression->line, expression->col);
        return TyUnknown;
    }
    const auto answer = mContext.resolved(mContext.declaredType(expression->answerType.get(), {}));
    if (!allowedEffectAnswer(answer)) {
        mContext.error("inline handlers require a scalar or scalar Result answer type",
                       expression->line, expression->col);
        return TyUnknown;
    }
    mContext.recordDeclarationReference(expression->operation.get(),
        expression->operation->name.size(), operation);
    mContext.recordDeclarationReference(requestName, requestName->name.size(), requested);
    expression->resolvedEffectOperation = operationKey;

    // The immediately invoked wrapper is the delimiter. Evaluate each
    // operand first, then move the suffix's live captures into its closure.
    // Only the handler executes until it calls the separately prepared thunk.
    auto boundary = located(std::make_unique<LambdaExpr>(), *expression);
    boundary->returnType = mContext.typeToAST(answer);
    boundary->body = located(std::make_unique<BlockStmt>(), *expression);
    for (auto statement = computation->stmts.begin(); statement != suspension; ++statement)
        boundary->body->stmts.push_back(std::move(*statement));
    expression->handler->hiddenEffectBindings = prefixBindings;
    std::vector<std::unique_ptr<Stmt>> handlerParameters;
    for (size_t index = 0; index < request->args.size(); ++index) {
        auto argument = located(std::make_unique<LetStmt>(), *request);
        argument->name = expression->continuationName + ".argument." + std::to_string(index);
        argument->typeAnnotation = mContext.typeToAST(operation->params[index].inferredType);
        argument->initializer = std::move(request->args[index]);

        auto parameter = located(std::make_unique<LetStmt>(), *expression);
        parameter->name = expression->parameterNames[index];
        parameter->initializer = located(std::make_unique<IdentifierExpr>(argument->name), *expression);
        handlerParameters.push_back(std::move(parameter));
        boundary->body->stmts.push_back(std::move(argument));
    }

    auto continuation = located(std::make_unique<LambdaExpr>(), *request);
    continuation->isOnce = true;
    continuation->returnType = mContext.typeToAST(answer);
    continuation->effectPrefixBindings = std::move(prefixBindings);
    Param received;
    received.name = receivedBinding->name;
    received.type = mContext.typeToAST(resumeType);
    continuation->params.push_back(std::move(received));
    computation->stmts.erase(computation->stmts.begin(), std::next(suspension));
    continuation->body = std::move(computation);
    const auto* continuationView = continuation.get();

    auto state = located(std::make_unique<LetStmt>(), *expression);
    state->name = expression->continuationName;
    state->initializer = std::move(continuation);
    boundary->body->stmts.push_back(std::move(state));
    for (auto& statement : expression->handler->stmts)
        handlerParameters.push_back(std::move(statement));
    expression->handler->stmts = std::move(handlerParameters);
    const auto* handlerView = expression->handler.get();
    boundary->body->stmts.push_back(std::move(expression->handler));

    const auto* boundaryView = boundary.get();
    expression->callee = std::move(boundary);
    const auto result = analyzeCall(expression);
    if (!blockAlwaysReturns(handlerView) || !blockAlwaysReturns(continuationView->body.get()))
        mContext.error("the handler and resumed computation must each return their answer on every path",
                       expression->line, expression->col);

    for (const auto& name : boundaryView->captures) {
        const auto* binding = mContext.lookupSymbol(name);
        const auto type = binding ? mContext.resolved(binding->type) : TyUnknown;
        if (!binding || !allowedEffectCapture(type) ||
            (binding->isHeapAllocated && !typeRequiresCleanup(type)) ||
            binding->relation != luna::ownership::Relation::Owned ||
            binding->usage == luna::ownership::Usage::Linear) {
            mContext.error("unsupported capture '" + name + "' across an inline effect boundary",
                           expression->line, expression->col);
            continue;
        }
        if (binding->usage != luna::ownership::Usage::Copy &&
            std::find(continuationView->captures.begin(), continuationView->captures.end(),
                      name) == continuationView->captures.end())
            mContext.error("affine capture '" + name + "' must belong to the resumed computation",
                           expression->line, expression->col);
    }
    return result;
}

void BodyAnalyzer::checkSuspendedBindings(const LambdaExpr& continuation, CaptureFrame& frame) {
    for (const auto& name : *continuation.effectPrefixBindings) {
        const auto* binding = mContext.lookupSymbol(name);
        if (!binding) continue;
        const auto type = mContext.resolved(binding->type);
        if (type->kind == TypeKind::Reference ||
            binding->relation != luna::ownership::Relation::Owned ||
            binding->usage == luna::ownership::Usage::Linear) {
            mContext.error("binding '" + name + "' cannot stay live at the effect request",
                           continuation.line, continuation.col);
            continue;
        }
        // Capturing a live owner also transfers its cleanup, even when the
        // suffix never reads it. Ownership checking validates the move at
        // the request, including loans and values consumed in the prefix.
        if ((binding->usage != luna::ownership::Usage::Copy || binding->isHeapAllocated) &&
            std::find(frame.captures.begin(), frame.captures.end(), name) == frame.captures.end())
            frame.captures.push_back(name);
    }
    size_t owners = 0;
    for (const auto& name : frame.captures) {
        const auto* binding = mContext.lookupSymbol(name);
        if (!binding) continue;
        mContext.mConstraints.defaultNumeric(binding->type);
        const auto type = mContext.resolved(binding->type);
        if (!allowedEffectCapture(type) ||
            (binding->isHeapAllocated && !typeRequiresCleanup(type)) ||
            binding->relation != luna::ownership::Relation::Owned ||
            binding->usage == luna::ownership::Usage::Linear) {
            mContext.error("unsupported capture '" + name + "' at the effect request",
                           continuation.line, continuation.col);
            continue;
        }
        if (binding->usage != luna::ownership::Usage::Copy || binding->isHeapAllocated)
            ++owners;
    }
    if (owners > 1)
        mContext.error("inline effect boundaries support at most one affine capture",
                       continuation.line, continuation.col);
}
