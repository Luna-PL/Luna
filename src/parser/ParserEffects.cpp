#include "Parser.h"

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

} // namespace

std::string Parser::freshEffectLocal() {
    return "$effect." + std::to_string(mNextEffectLocal++);
}

std::unique_ptr<Expr> Parser::parseHandledEffect() {
    const auto start = mTokens[mPos - 1];
    if (!check(TokenKind::Identifier) || peek().lexeme != "handler") {
        addError("expected 'handler' after 'with'");
        return std::make_unique<IntLiteralExpr>(0);
    }
    advance();
    if (mParsingEffectBoundary)
        addErrorAt(start, "nested effect handlers are not supported");
    const auto nested = std::exchange(mParsingEffectBoundary, true);

    auto expression = std::make_unique<HandledEffectExpr>();
    expression->sourcePath = mSourceName;
    expression->line = start.line;
    expression->col = start.col;
    const auto operationLocation = peek();
    std::string operation;
    if (!parseQualifiedName(operation))
        addError("expected an operation name after 'with handler'");
    expression->operation = std::make_unique<IdentifierExpr>(std::move(operation));
    expression->operation->sourcePath = mSourceName;
    expression->operation->line = operationLocation.line;
    expression->operation->col = operationLocation.col;

    consume(TokenKind::LParen, "Expected '(' before handler parameters");
    std::unordered_set<std::string> names;
    std::vector<std::string> parameters;
    do {
        if (!match(TokenKind::Identifier)) {
            addError("expected a handler parameter or continuation name");
            break;
        }
        const auto& name = mTokens[mPos - 1];
        if (!names.insert(name.lexeme).second)
            addErrorAt(name, "duplicate handler parameter '" + name.lexeme + "'");
        parameters.push_back(name.lexeme);
    } while (match(TokenKind::Comma));
    consume(TokenKind::RParen, "Expected ')' after handler parameters");
    consume(TokenKind::Arrow, "Expected '->' before handler answer type");
    expression->answerType = parseType();

    const auto savedUsage = std::exchange(mUsageDefault, luna::ownership::Usage::Copy);
    const auto savedStop = std::exchange(mStopBeforeBlockBrace, false);
    auto savedBinder = std::exchange(mContinuationBinder, {});
    auto savedLocal = std::exchange(mContinuationLocal, {});
    if (!parameters.empty()) {
        mContinuationBinder = std::move(parameters.back());
        parameters.pop_back();
        expression->parameterNames = std::move(parameters);
        mContinuationLocal = freshEffectLocal();
        expression->continuationName = mContinuationLocal;
    }
    expression->handler = parseBlock();
    mContinuationBinder.clear();
    mContinuationLocal.clear();
    expression->computation = parseBlock();
    mContinuationBinder = std::move(savedBinder);
    mContinuationLocal = std::move(savedLocal);
    mStopBeforeBlockBrace = savedStop;
    mUsageDefault = savedUsage;
    mParsingEffectBoundary = nested;
    return expression;
}

void Parser::parseContinuationOperand() {
    consume(TokenKind::LParen, "Expected '(' before the continuation");
    const auto name = consume(TokenKind::Identifier, "Expected the handler continuation name");
    if (name.lexeme != mContinuationBinder)
        addErrorAt(name, "expected this handler's continuation '" + mContinuationBinder + "'");
}

std::unique_ptr<Expr> Parser::parseEffectResumeInitializer() {
    const auto start = mTokens[mPos - 1];
    auto resume = std::make_unique<EffectResumeInitializer>();
    resume->sourcePath = mSourceName;
    resume->line = start.line;
    resume->col = start.col;
    resume->continuationName = mContinuationLocal;
    parseContinuationOperand();
    consume(TokenKind::Comma, "Expected ',' before the resume value");
    resume->value = parseExpr();
    consume(TokenKind::RParen, "Expected ')' after the resume value");
    return resume;
}

std::unique_ptr<Stmt> Parser::parseEffectAbort() {
    parseContinuationOperand();
    consume(TokenKind::RParen, "Expected ')' after the continuation");
    consume(TokenKind::SemiColon, "Expected ';' after abort");
    auto block = std::make_unique<BlockStmt>();
    auto discarded = std::make_unique<LetStmt>();
    auto moved = std::make_unique<MoveExpr>();
    moved->operand = std::make_unique<IdentifierExpr>(mContinuationLocal);
    discarded->name = freshEffectLocal();
    discarded->initializer = std::move(moved);
    block->stmts.push_back(std::move(discarded));
    return block;
}

void Parser::appendBlockStatement(BlockStmt& block, std::unique_ptr<Stmt> statement) {
    auto* binding = dynamic_cast<LetStmt*>(statement.get());
    auto* resume = binding ? dynamic_cast<EffectResumeInitializer*>(binding->initializer.get())
                           : nullptr;
    if (resume) {
        // The argument is evaluated at resume construction. The invocation
        // and the transfer out of the capture happen when the thunk is called.
        auto value = located(std::make_unique<LetStmt>(), *resume);
        value->name = freshEffectLocal();
        value->initializer = std::move(resume->value);

        auto thunk = located(std::make_unique<LambdaExpr>(), *resume);
        thunk->isOnce = true;
        thunk->body = located(std::make_unique<BlockStmt>(), *resume);
        auto owned = located(std::make_unique<LetStmt>(), *resume);
        owned->name = freshEffectLocal();
        auto moved = located(std::make_unique<MoveExpr>(), *resume);
        moved->operand = located(std::make_unique<IdentifierExpr>(resume->continuationName), *resume);
        owned->initializer = std::move(moved);
        auto invocation = located(std::make_unique<CallExpr>(), *resume);
        invocation->callee = located(std::make_unique<IdentifierExpr>(owned->name), *resume);
        invocation->args.push_back(located(std::make_unique<IdentifierExpr>(value->name), *resume));
        auto returned = located(std::make_unique<ReturnStmt>(), *resume);
        returned->value = std::move(invocation);
        thunk->body->stmts.push_back(std::move(owned));
        thunk->body->stmts.push_back(std::move(returned));
        block.stmts.push_back(std::move(value));
        binding->initializer = std::move(thunk);
    }
    block.stmts.push_back(std::move(statement));
}
