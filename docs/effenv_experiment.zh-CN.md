# EffEnv 实验分支：与 Luna 0.3 的接点

> 工作草案，未实现的提案。分支 `experiment/effenv-design` 不改变 `main` 的 0.3
> 语义。下述代码是说明类型与求值顺序的伪代码，不是当前 Luna 可解析的源码。

## 要检验的问题

能否让一个**强类型的一等处理环境**与普通函数/闭包结合，使绑定后的计算继续使用
Luna 的闭包与所有权机制，并在调用之前发现未满足的效应需求？这里的成果须用实现
和同一组案例验证；一等续体、部分处理、延迟分支本身均已有相关工作，不是原创声明。

本实验与 `docs/luna_0.3_design.zh-CN.md` 的 C005（不引入 effect）和
`docs/fragments.zh-CN.md` 的 Slot/Fragment 契约**有意冲突**：它是拟替代旧控制
表面的实验线，不是向稳定 0.3 追加一种 `apply` 重载。旧语法、ABI、容器和测试在
原型就绪前均不得直接删改。

Slot/Fragment 还承担宿主候选发现、版本固定、动态注入和热替换等任务；新效应
模型首先解决计算与处理器的绑定，**不会自动取代这些宿主能力**。正式删除旧机制
之前，需要分别给出迁移方案或明确接受功能缩减。

## 最小用户模型

1. `effect op(args)` 是显式请求，普通 `op(args)` 仍是普通调用。请求身份由解析后
   的名义符号（必要时包含泛型实例）确定，而非字符串；借用普通函数签名规定参数
   和恢复值类型是候选方案，不以该函数是否纯或是否有默认实现作为安全依据。
2. `handler` 构造一等 EffEnv。定义与实例、实例与某次调用的活动处理边界分别是
   不同的概念；单纯保存实例不会捕获当前调用栈。
3. `apply(f, env)` **只构造闭包**，不运行 `f`。调用闭包才建立处理边界并运行
   `f`。`with env { body }` 可作为立即运行的表层写法，暂不作为第一阶段必需项。
4. `resume(k, value)` **只构造闭包**；调用所得闭包才恢复定界续体。第一阶段
   限定单次恢复、同一结果类型、一个 handler 边界；多次恢复和 COW 另设阶段。
5. `abort` 表示放弃未运行的续体并执行清理。正常返回、异常/失败、放弃续体的
   清理路径都必须可观察且与 Luna 的所有权规则一致。

概念类型（不规定最终语法）：

```text
f    : Fn<A -> B, needs {Read, Log}>
env  : EffEnv<handles {Read}, needs {}>
g    = apply(f, env) : Closure<A -> B, needs {Log}>
g(a) // 编译期可知缺少 Log 时拒绝；不先运行一部分 f
```

如果 handler 本身还需要其他请求，其开放需求也应计入结果。第一阶段为避免
`handles` 与 `needs` 的同名遮蔽歧义，拒绝重复处理同一请求的嵌套绑定；随后再
定义明确的词法优先级、转发和部分绑定规则。仅在类型信息不完整的动态边界，
才能考虑运行时验证；其余调用保持静态检查。

**资源规则：**拥有状态的 EffEnv 可移动进闭包并由闭包负责析构；借来的状态
必须受其借用期限约束。当前源码闭包仍拒绝捕获借用 binding，故原型第一阶段
仅使用 Copy 或已有的显式 affine move 路径。不得把续体逃逸、共享和多次调用
假定为现有闭包机制已支持的能力。

## 仓库实情及实现接点

| 已有基础 | 证据与可复用部分 | 缺口 |
| --- | --- | --- |
| 捕获式闭包 | `src/core/TypeSystem.h` 的 `TypeKind::Closure` 与 `capturedFields`；MoonIR `MakeClosure` / `EnvLoad`；`src/codegen/CodeGeneratorCalls.cpp` 的闭包调用 | 函数类型尚无开放请求维度；`apply` 产生的闭包需可验证的环境布局 |
| 所有权与清理 | `src/sema/OwnershipCheckerExpressions.cpp`、`src/codegen/CodeGeneratorCleanup.cpp`；Copy 与 affine 捕获回归 | 借用捕获仍被明确拒绝；续体逃逸和多次恢复的资源状态无规则 |
| 旧控制机制 | `src/parser/AST.h` 的 `ApplyStmt`/`ResumeStmt`；`src/parser/ParserStatements.cpp` 的 `apply fragment {}` 和 `resume;` | 旧 `apply` 只接受静态 Fragment 或计划中的 Ref，旧 `resume` 是语句；不能仅改名冒充新语义 |
| 部分动态传播 | `docs/fragments.zh-CN.md` 描述了旧 RuntimeSlot 的定界 callback 与按需 context 传播 | 旧 callback 是 stack-scoped、single-shot，不能直接返回为新模型的延迟闭包 |

特别注意：0.3 设计文档 C016 的早期切片写过「仅支持 Copy 捕获」，但目前
`tests/semantic_regressions.cmake` 已有 affine move 捕获通过的回归；借用捕获仍
是预期错误。实现判断以当前源码和测试为准。

## 最小实现次序

1. **规格与检查：**独立添加请求身份和开放需求的语义表示；实现“请求/普通调用
   不混淆”“部分绑定后剩余需求正确”“调用缺需求时拒绝”的检查。先不涉及 CPS。
2. **可执行单次处理：**先支持一个不逃逸的 handler 和单次请求，经验证 IR
   显式传递环境及定界 continuation，正常/放弃两条路径均清理正确。保留普通
   无效应函数 ABI；仅对可能暂停及传播暂停的调用引入适配。
3. **`apply` 闭包：**使用现有闭包布局与调用路径表达拥有型 EffEnv，证明调用时
   建立处理边界；测试函数返回、嵌套调用和环境析构。
4. **后续独立研究：**借用型 EffEnv、重复同名处理器、跨边界续体、multi-shot、
   COW、跨模块 ABI。前三步通过前不把它们算作已实现。

## 验收案例与对照

最小案例：一个异常式放弃请求、一个返回值后单次恢复的请求、`{Read,Log}`
的部分绑定、未满足 `Log` 的编译失败、持有 affine 状态的环境在正常执行及
丢弃闭包时恰好清理一次。实现阶段为这些**语义差别**增加测试，不为单纯的
语法重命名添加测试。

论文对照将 EAC 2020/System Ξ 作为出发点，以 Boxes/System C 和当前 Effekt
的一等函数、捕获与调度器案例作为直接对照。性能结论主要来自 Luna 内相同后端
的对照配置；跨语言数字仅作补充。特别比较 `resume(k,v)` 与已有的
`box { resume(v) }`：若仅少写一个包装，不能据此宣称表达能力提升。

目前最准确的贡献表述是：**评估强类型 EffEnv 的函数式绑定能否在 Luna 的闭包
和所有权框架下提供清楚的效应处理接口，以及为此实际需要增加哪些类型、控制
流和运行时机制。** 是否比已有系统更简单、更安全或更快，留待证据判定。

## 当前原型进度

`src/core/EffectRequirements.h` 实现了独立于 AST 的最小集合规则：基于已解析
操作 `SymbolId` 与泛型参数的 canonical `TypeId` 计算部分绑定后的剩余需求，
携带已绑定的请求集合，并拒绝空身份、
重复 handler、handler 自身同名需求及只能由内层绑定满足的外层需求。
`tests/effect_requirements_test.cpp` 覆盖部分绑定、补齐后调用、handler 自身
开放需求、泛型实例不混淆、函数与闭包类型身份和上述拒绝路径。`TypeSystem`
的 Function/Closure 类型已可保存开放需求，`TypeRelations` 对非空需求纳入
TypeId/ShapeId；空需求保留旧 0.3 身份。封存的 MoonIR `TypeRecord`
已保留需求，`TypeMaterializer` 可重建，Verifier 会拒绝非 callable 或空操作身份。
0.3/0.4 Moon Container wire 尚无相应字段，编码器明确拒绝非空需求，避免跨容器
静默丢失安全信息；未来须设计新版本、解码验证和兼容策略。
该测试可用 C++17 编译器单独运行；CMake/CTest
也已注册，但完整 Luna 构建仍依赖 LLVM 20–22。

**尚未实现：**Luna 源码的 `effect` / `handler` 解析、开放需求的类型推断、
`apply(f, env)` 闭包生成、定界续体和新控制流 lowering。当前原型不能运行
文中的伪代码，也不能替代旧 Slot/Fragment。
