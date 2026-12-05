# EffEnv 实验分支：与 Luna 0.3 的接点

> 实验分支 `experiment/effenv-design` 支持请求与开放需求的前端检查，以及单 handler、
> 单次请求的可执行切片。「最小用户模型」描述完整提案，「单次处理的可执行范围」
> 给出当前可运行的源码。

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
2. `handler` 定义处理策略。一等 `EffEnv` 保存处理器实例，可保存、传递、组合和
   捕获。调用绑定后的闭包才建立活动处理边界，届时才有可定界的调用栈。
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
| 捕获式闭包 | `src/core/TypeSystem.h` 的 `TypeKind::Closure` 与 `capturedFields`；MoonIR `MakeClosure` / `EnvLoad`；`src/codegen/CodeGeneratorCalls.cpp` 的闭包调用 | 函数类型已携带开放需求；`apply` 产生的闭包需可验证的环境布局 |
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

### 设计假设与对照

- EAC 2020 从调用点所需的能力出发，经显式传递能力实现有词法作用域的处理器。
  Luna 先在类型里积累请求集合，再检验一等 EffEnv 如何供给能力并在调用时建立活动
  边界。名义请求身份与某次调用中的处理器实例需要分别表示。
  [EAC 2020 / System Ξ](https://pl.cs.uni-tuebingen.de/publications/brachthaeuser20effects/)
- System C 用装箱把依赖作用域的计算转成一等值，在类型上保留捕获的信息。Luna
  需要另外验证拥有型环境的移动与析构，并为借用型环境证明它的有效期。
  [Boxes / System C](https://pl.cs.uni-tuebingen.de/publications/brachthaeuser22effects/)
- Effekt 已展示把恢复包装进 thunk，排队后再调用，也展示了两个恢复分支。另一组
  对照可用 OCaml 5 的单次续体加普通 thunk，考察延期、单次消费与放弃时的资源义务。
  实验应记录显式包装数、所需类型标注、活动边界和捕获限制，并在 Luna 内比较相同
  后端下的分配、捕获、恢复、清理与普通调用成本。
  [Effekt 调度器](https://effekt-lang.org/docs/casestudies/scheduler)
  [OCaml 5 单次续体](https://ocaml.org/manual/5.3/effects.html)

一等续体、能力捕获、延迟分支和 COW 已有先例。本实验评估这些机制能否与 Luna
的所有权及 ABI 配合，以及组合后的使用成本、编译器复杂度、安全边界和运行时成本。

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

### 已实现的前端保证

`effect op(args)` 与 `op(args)` 各有独立语义。`needs [op, ...]` 是当前
实验的显式需求契约。声明阶段解析每个操作并去除顺序差异，允许前向引用。
请求的键采用已有声明 `SymbolId`。同名且同签名的不同模块声明具有不同身份。
请求的参数、所有权契约和表达式结果来自该操作的普通签名，普通调用则检查
被调用函数自身的开放需求。下面的源码可以通过前端检查。

```luna
fn read(key: i32) -> i32 { return key; }

fn fetch(key: i32) -> i32 needs [read] {
    return effect read(key);
}

fn forward(key: i32) -> i32 needs [read] {
    let pending = fetch;
    return pending(key);
}

fn main() -> i32 { return read(0); }
```

当前只接受唯一解析的普通非泛型模块函数作为操作，参数和结果须有显式类型。
`needs` 适用于普通非泛型模块函数，入口、FFI、GPU、编译期函数和方法没有该契约。
函数值的需求会保留在本地推断和泛型实例的签名中。普通调用、间接调用、选择或
声明引用既有的类型路径都会检查调用契约；普通函数类型标注不能抹去需求。普通 lambda 不从定义位置
继承需求，迭代器回调要求其自身需求为空。尚无效应集合推断或效应多态。
`luna analyze --message-format=json` 执行前端语义和既有所有权检查，
`check`、`build` 和 `run` 遇到开放需求会在 MoonIR 降低入口报错。

### 单次处理的可执行范围

当前语法用内联 `with handler` 同时指定策略和立即执行的边界。处理块的最后一个
形参是续体名。计算块用顶层普通 `let` 的初始化式请求同一个名义操作。
请求之前的语句在计算的词法作用域内执行，可分支、提前返回或通过 `?` 传播
失败。提前退出时不会激活处理器。处理块与恢复后的计算块显式返回同一答案类型。

```luna
fn read(key: i32) -> i32 { return key; }

fn main() -> i32 {
    return with handler read(key, k) -> i32 {
        let pending = resume(k, key + 1);
        print(100);
        return pending();
    } {
        let value = effect read(41);
        print(value);
        return 0;
    };
}
```

请求参数在进入 handler 前按顺序求值。上例先打印 `100`，调用 `pending()` 后才
打印 `42`。`let pending = resume(k, value)` 求值并保存 `value`，把 `k` 转移进
一个待调用的 affine 闭包。`abort(k);` 消费续体并在下一条处理语句前清理其状态。
从处理块退出也会清理仍持有的续体或待调用闭包。空环境的单次闭包仍然是 affine，
因此两次恢复、两次调用和恢复后放弃都由所有权检查拒绝。当前 `resume` 位于
处理块中的 `let` 初始化式，`abort` 是处理块中的语句。

这个切片接收 Copy 标量请求参数和恢复值，返回标量或标量 `Result`。计算在跨越
暂停点前可携带 Copy 标量和至多一个有所有权的 affine 捕获，限于字符串或只含
标量字段的普通结构体，也允许没有清理义务的 affine 标量。借用、活跃借用中的
所有者、线性值及更宽的捕获布局由现有检查或实验边界拒绝。计算在请求前声明的
拥有型局部量随续体转移，即使计算后缀没有读取该值。处理块不可见这些局部量。
切片要求请求前的顶层拥有型绑定在暂停时仍可整值移动；可在请求之前用嵌套块结束
较短的资源或借用生命周期。请求前的顶层绑定暂不支持同名遮蔽。多个活跃所有者、
已消费绑定的活跃性分析及借用跨暂停仍待验证。

前端把计算后缀与 `resume` 生成的 thunk 转成普通闭包程序，再走类型检查、所有权
检查及 canonical MoonIR 验证。`TypeId` 与 `ShapeId` 保留单次闭包属性，旧
Moon Container 0.3/0.4 拒绝编码该类型。JIT 与 Native AOT 使用现有闭包调用和
清理路径，普通无暂停调用继续使用普通 ABI。未绑定的开放函数仍在 lowering
入口拒绝。

### 直接调用传播

计算块也可用模块限定的普通调用作为暂停绑定，例如 `let value = input::fetch(key);`。
当前仅专门化私有的直接尾转发链。链上的每个函数都有显式的 Copy 标量签名、同一项
已解析的开放需求和单条 `return`，其表达式直接调用下一层或请求该操作。尾部参数
可重排、重复或舍弃形参。最外层调用实参仍按源码顺序各求值一次，终点按普通操作签名
将值交给处理块。这条路径复用正常的名字解析与类型检查，再把已验证的参数转发消解
成一个请求；已专门化的开放函数不生成普通 ABI，悬空的运行时函数引用会在 lowering
时报错。循环转发、非尾调用、额外需求或尾部参数计算均不在这个切片支持范围内。

### 当前实验结论与下一步

JIT 和 Native AOT 的可观察测试覆盖了请求参数求值、延迟恢复、显式放弃、
丢弃未调用的闭包和 `Result` 的 `?` 失败路径。受支持的资源在对应路径上清理
恰好一次。直接转发测试同时验证了前向引用、参数求值顺序及重排、重复和舍弃。
当前 CPS 降低支持一处请求及受限的直接尾转发。一般跨函数暂停、可存储的一等
EffEnv、延迟 `apply`、嵌套处理和 multi-shot 尚待实现。当前没有运行时性能
比较数据。

下一步扩展到非尾直接调用，让续体覆盖调用者与被调用者的剩余计算和清理义务。
分支或循环内部的请求、多个活跃所有者的清理次序以及借用的可暂停边界仍需独立设计。此后再检验部分绑定后的闭包、嵌套边界、
作用域逃逸、跨模块 ABI 及 Slot/Fragment 宿主职责的迁移。多次恢复只允许分叉
明确可复制的状态，COW 的范围限定在这些状态，各分支已发生的外部写入照常生效。
