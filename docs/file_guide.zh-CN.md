# Luna 仓库文件与职责指南

> 文档类别：实现说明 / 项目规范
> 适用版本：Luna 0.3.0 开发期
> 状态：Internal
> 规范性：规范
> 实现核对：待本次提交确认（2026-07-31）

本文是 Luna 仓库物理目录和文件职责的唯一权威索引。它回答“代码或文档应该放到
哪里”，不重新定义语言语义；语言契约以当前参考文档和 0.3 总体设计为准。
[0.2 Alpha 语义基线](reference/semantic_baseline_0.2.md)只作为冻结的迁移证据保留。

## 1. 使用规则

1. 每个仓库文件必须出现在本文末尾的精确清单中，并继承最近的目录规则；有逐文件
   条目时，以逐文件条目为准。
2. 一个文件只应有一个主要职责。跨越两个以上阶段的编排放入专门 orchestrator，
   不把新阶段继续堆进已有实现文件。
3. `.h` 声明边界和稳定数据形状；`.cpp` 实现该边界。只有确有跨翻译单元复用价值
   的逻辑才能进入头文件。
4. `src/` 不依赖 `tests/`、`examples/` 或 `benchmarks/`。`core` 不依赖 driver、
   parser、sema、MoonIR 或 codegen；后端不得反向调用语义分析。
5. 测试脚本负责断言，fixture 只负责输入。示例负责教学，不作为唯一回归证据。
6. 规范事实只写在一个文档中；README、架构图和专题文档只能摘要并链接。
7. 新增、移动或删除文件必须同步更新本指南；`luna.file-guide-inventory` 会检查
   精确清单，防止未登记文件进入仓库。
8. 面向人的 Markdown 默认使用英文文件名和英文内容；中文使用同名 `.zh-CN.md`
   伙伴文件。源码、fixture、lockfile、许可证和机器配置不复制成翻译版本。

## 2. 依赖方向

```text
main -> driver
driver -> package/parser -> sema -> MoonIR -> codegen
                         \-> selector / instantiation
codegen -> runtime ABI

core / diagnostics 只能被上层消费，不得反向依赖上层
stdlib、examples、benchmarks、tests 是编译器的消费者
```

允许为了数据模型而跨层包含声明，但不得借此执行逆向阶段调用。例如 MoonIR 可以
保存类型身份，不能重新查询 `SemanticAnalyzer`；codegen 可以消费 cleanup
obligation，不能重新推导所有权。

## 3. 目录职责

| 目录 | 主要职责 | 不得承载 |
|---|---|---|
| `.github/workflows/` | CI、Sanitizer、跨平台构建与发布自动化 | 语言语义、只在 CI 才成立的修复 |
| `benchmarks/` | 可复现性能工作负载和运行脚本 | 正确性门禁、无环境说明的性能承诺 |
| `docs/` | 用户文档、实现说明、路线与发布边界 | 重复的权威语言规则 |
| `docs/reference/` | Alpha 规范、语义基线、类型与错误模型 | 教程、路线图、临时状态 |
| `examples/` | 独立、可阅读的语言用例 | 唯一回归证据、测试断言 |
| `examples/full_showcase/` | 完整 workspace/package 集成示例 | 编译器内部测试逻辑 |
| `src/` | 编译器和嵌入式 Runtime 实现 | 测试数据、教程 |
| `src/core/` | 无前后端依赖的类型、身份、布局、所有权和 sysmeta 模型 | AST、符号表、LLVM |
| `src/diagnostics/` | 跨阶段诊断格式 | 阶段专属语义判断 |
| `src/driver/` | 命令解析、流水线编排、REPL、JIT/AOT 外围 | 词法/语义/codegen 规则本身 |
| `src/lexer/` | token 定义与词法分析 | AST 或类型检查 |
| `src/parser/` | AST 数据结构与语法分析 | 类型推断、LLVM lowering |
| `src/sema/` | 名字、类型、trait、所有权和借用检查 | MoonIR 优化、机器 ABI |
| `src/selector/` | 声明候选选择的独立模型 | parser 或 codegen 编排 |
| `src/instantiation/` | 泛型实例请求、状态和稳定身份 | AST 语义克隆、LLVM emission |
| `src/moonir/` | 唯一后端 IR、lowering、验证、优化和打印 | 源码名字解析、目标机器细节 |
| `src/codegen/` | 已验证 MoonIR 到 LLVM/JIT/AOT 的 lowering | 重新执行语义或所有权推断 |
| `src/runtime/` | Runtime ABI、宿主服务、GPU backend 与插件边界 | 编译期语义 |
| `src/package/` | package/module/workspace/lock 装载 | 远程 registry 的未实现行为 |
| `src/macro/` | 当前宏处理组件边界 | 未实现语法的虚假入口 |
| `stdlib/` | 随发行包安装的 Luna 核心/标准库 workspace | 编译器硬编码语义的重复实现 |
| `tests/` | CTest 驱动、ABI 测试和断言 | 用户教程 |
| `tests/fixtures/` | 正例/负例/package/workspace 输入数据 | CMake 断言或测试编排 |
| `tests/fixtures/packages/` | 多文件 package 装载与诊断输入 | manifest/workspace 测试逻辑 |
| `tests/fixtures/workspaces/` | workspace/lock/package 图输入 | 网络依赖 |
| `tools/` | 开发者辅助命令 | CI 唯一可用的隐式步骤 |

`src/*` 子目录内未单列的未来文件必须遵守该子目录规则。fixture 的 `_invalid`
后缀表示预期拒绝；无该后缀的 `.luna` 文件表示正例、运行时失败用例或由测试脚本
明确说明的特殊输入。fixture 文件名描述其唯一测试主题。

## 4. 根文件与自动化

| 文件 | 主要职责 | 边界 |
|---|---|---|
| `.gitattributes` | 跨平台固定 shell 脚本使用 LF | 不改变源码和文档的默认换行策略 |
| `.gitignore` | 排除构建树和生成产物 | 不隐藏应版本化的源码/基线 |
| `CMakeLists.txt` | 声明目标、安装布局和 CTest 注册 | 测试断言进入 `tests/*.cmake` |
| `VERSION` | 完整发行版本字符串的唯一文本源 | 不保存构建号或平台后缀 |
| `CHANGELOG.md` | 用户可观察变化和迁移记录 | 不取代当前参考 |
| `README.md` | 英文项目入口 | 只摘要并链接权威文档 |
| `README.zh-CN.md` | 中文项目入口 | 与英文入口指向同一事实来源 |
| `LICENSE-MIT` | MIT 许可证原文 | 不加入项目说明 |
| `LICENSE-APACHE` | Apache-2.0 许可证原文 | 不加入项目说明 |
| `.github/workflows/linux-ci.yml` | Linux C++17/C++23、严格警告、ASan/UBSan 与 generation／Fragment 独立 TSan 门禁 | 不发布产物 |
| `.github/workflows/macos-ci.yml` | macOS 稳定核心门禁 | 不声明其他 macOS 版本兼容 |
| `.github/workflows/windows-ci.yml` | Windows MSYS2 UCRT64 门禁 | 不代表 MSVC/MSVCRT 支持 |
| `.github/workflows/windows-jit-relocation.yml` | 手动重复 Windows CLANG64 ASan canonical JIT，保留逐次日志 | 仅诊断，不代替平台门禁 |
| `.github/workflows/release.yml` | tag 校验、三平台预编译包、校验和及 prerelease | 不绕过平台测试直接发布 |
| `.github/workflows/release-evidence.yml` | 核对 lock 指定的公开 release 元数据与资产摘要 | 不创建或修改 release |

## 5. 生产源码逐文件职责

### 5.1 入口、driver 与 package

| 文件 | 主要职责 |
|---|---|
| `src/main.cpp` | 最薄进程入口；把 `argc/argv` 交给 driver |
| `src/Version.h` | 编译期版本常量，与 `VERSION` 同步 |
| `src/driver/Driver.h` | driver 顶层 `run` 接口 |
| `src/driver/Driver.cpp` | 命令分派和顶层退出状态 |
| `src/driver/DriverSupport.cpp` | build 产物路径、CLI/JSON 输出及 analysis 协议辅助实现 |
| `src/driver/DriverInternal.h` | Driver 命令分派与辅助实现之间的私有接口 |
| `src/driver/CommandLine.h` | CLI 选项和解析结果数据结构 |
| `src/driver/CommandLine.cpp` | `check/run/build` 参数解析和组合约束 |
| `src/driver/CompilerPipeline.h` | 文件/内存源码到 MoonIR/codegen 的编排接口 |
| `src/driver/CompilerPipeline.cpp` | 顺序执行 frontend、MoonIR 与 codegen 阶段 |
| `src/driver/AotLinker.h` | native AOT 链接请求接口 |
| `src/driver/AotLinker.cpp` | 无 shell 拼接地启动外部 linker |
| `src/driver/MoonGeneration.h` | 已验证 Moon Container 到 retained-JIT generation 的 staging/load-once 内部适配接口 |
| `src/driver/MoonGeneration.cpp` | host target 验证、content identity 预检、load-once 去重、ORC function entry、descriptor 与 decoded-module/JIT lease 适配 |
| `src/driver/NativeArtifact.h` | Native proof 构造/封印、显式 trust 验证与 verified loader 接口 |
| `src/driver/NativeArtifact.cpp` | 规范摘要、proof/trust 编码、密封与验证 |
| `src/driver/NativeArtifactLoading.cpp` | 私有 staging、动态装载与 typed registry 验证 |
| `src/driver/NativeArtifactInternal.h` | proof 与 loader 共享的私有摘要边界及资源上限 |
| `src/driver/NativeGeneration.h` | verified Native library 到 executable generation 的 staging/load-once 内部适配接口 |
| `src/driver/NativeGeneration.cpp` | proof content identity 预检、load-once 去重、registry binding、entry 与 library lease 适配 |
| `src/driver/Repl.h` | 可注入流、worker 与资源策略的 Alpha REPL 接口 |
| `src/driver/Repl.cpp` | REPL 命令循环、cell 契约、声明累计和源码组装 |
| `src/driver/ReplExecution.cpp` | worker 预热、父进程调度、输出预算、超时与有界回收 |
| `src/driver/ReplWorker.cpp` | 隐藏 worker 入口、前端/codegen/JIT 与结果发布 |
| `src/driver/ReplProtocol.h/.cpp` | 长度定界请求和两阶段结果协议；不执行平台 I/O |
| `src/driver/ReplTiming.h/.cpp` | worker 阶段与父进程时间线的 `--timings` 报告器 |
| `src/driver/ReplTransport.h/.cpp` | Windows Pipe/Event 与 POSIX socketpair 传输封装 |
| `src/driver/ReplProcess.h/.cpp` | Job Object/进程组、资源限制、重定向和句柄保护 |
| `src/package/Package.h` | package/module/workspace 装载结果和 loader 接口 |
| `src/package/Package.cpp` | manifest、lock、源码图装载与 package 合并 |
| `src/package/PackageManager.h` | package 管理组件的公开边界 |
| `src/package/PackageManager.cpp` | package 图、workspace 与 source 合并编排；不得虚构远程解析 |
| `src/package/PackageParsing.cpp` | manifest、workspace、lock 与 source 文件解析及路径约束 |
| `src/package/PackageParsingInternal.h` | package 装载编排与解析实现之间的私有接口 |

### 5.1.1 MoonRuntime evolution

| 文件 | 主要职责 |
|---|---|
| `src/runtime/Evolution.h` | 已安装的 EV004 C++17 宿主控制面入口与 API version |
| `src/runtime/MoonRuntime.h` | EV001–EV004 generation identity、独立 materialization key、lease、typed requirement、load-once、staging、pinned/switchable reference、activation 与 rollback 公开 C++ 源级接口 |
| `src/runtime/MoonRuntime.cpp` | verify/resolve/initialize、同内容／同配置首次发布去重、一次性安全点、原子 activation、typed pinned/switchable 与 rollback 状态机 |

### 5.2 core、lexer、parser 与 diagnostics

| 文件 | 主要职责 |
|---|---|
| `src/core/Ownership.h` | relation、usage、contract 和 cleanup action 基础模型 |
| `src/core/SysMeta.h` | 编译器派生 sysmeta facts |
| `src/core/StableIdentity.h` | Type/Symbol/Contract/Shape/ABI layout 的强类型稳定 ID 与域分离 hash |
| `src/core/TypeIdentity.h` | TypeId/ShapeId 域和身份接口 |
| `src/core/TypeSystem.h` | 目标无关 canonical `Type` 数据模型 |
| `src/core/TypeRelations.h` | 类型等价、形状和身份关系接口 |
| `src/core/TypeRelations.cpp` | 类型关系实现 |
| `src/core/TypeLayout.h` | Alpha 固定布局查询接口 |
| `src/core/TypeLayout.cpp` | 类型 size/alignment/layout 实现 |
| `src/diagnostics/Diagnostic.h` | 统一结构化诊断记录、人类渲染、JSONL 序列化和源码位置展示 |
| `src/lexer/Token.h` | token kind 与 token 数据 |
| `src/lexer/Lexer.h` | lexer 接口 |
| `src/lexer/Lexer.cpp` | 源码字符到 token 与词法诊断 |
| `src/parser/AST.h` | 源码 AST、类型 AST 和 typed annotation 容器 |
| `src/parser/Parser.h` | parser 接口和恢复状态 |
| `src/parser/Parser.cpp` | token 到 AST 与语法恢复诊断 |

### 5.3 sema、selector 与 instantiation

| 文件 | 主要职责 |
|---|---|
| `src/sema/TypeSystem.h` | sema 使用的约束求解声明和共享类型入口 |
| `src/sema/TypeSystem.cpp` | 类型字符串、约束和 sema 类型辅助实现 |
| `src/sema/PredefinedTypes.h` | 不可变预定义类型名称、形式与解析接口 |
| `src/sema/PredefinedTypes.cpp` | 原子类型 singleton 和参数化内置类型的唯一 formation registry |
| `src/sema/Inference.h` | 局部类型推断数据结构/算法 |
| `src/sema/SymbolTable.h` | scope、symbol kind 和 symbol info 接口 |
| `src/sema/SymbolTable.cpp` | 词法 scope 与名字绑定实现 |
| `src/sema/BodyAnalyzer.h` | 函数体语义分析组件的窄接口 |
| `src/sema/BodyAnalyzer.cpp` | 函数、类型声明与 binding usage 的主体分析入口 |
| `src/sema/BodyAnalyzerStatements.cpp` | binding、return、loop 与通用 statement/block 分派 |
| `src/sema/BodyAnalyzerPatterns.cpp` | match、record 与 variant 构造语义 |
| `src/sema/BodyAnalyzerClosures.cpp` | try、lambda、capture 与 closure 类型语义 |
| `src/sema/CompileTimeEvaluator.h` | 编译期求值组件的窄接口 |
| `src/sema/CompileTimeEvaluator.cpp` | const、constraint、selector 与 reflection/sysmeta 编译期求值 |
| `src/sema/ControlAnalyzer.h` | Slot/Fragment/apply 控制分析组件的窄接口 |
| `src/sema/ControlAnalyzer.cpp` | 控制契约、候选作用域和 fragment 路径一致性分析 |
| `src/sema/DeclarationCollector.h` | 声明收集/注册组件的窄接口 |
| `src/sema/DeclarationCollector.cpp` | 声明、metadata、FFI 和初始 trait/impl contract 注册 |
| `src/sema/SemanticAnalysisSupport.h` | Sema 组件共享且无可变状态的纯辅助函数 |
| `src/sema/SemanticAnalyzer.h` | tooling/compiler 使用的稳定语义分析 facade，含只读 Symbol Catalog 访问 |
| `src/sema/SemanticAnalyzer.cpp` | facade 生命周期和对内部 context 的窄委托 |
| `src/sema/SemanticContext.h` | 当前唯一内部语义状态、catalog 和组件抽取接口 |
| `src/sema/SemanticContext.cpp` | 语义编排、跨组件委托和唯一共享状态服务 |
| `src/sema/SemanticContextAccess.h` | 五个组件各自可访问的状态和服务 capability |
| `src/sema/SemanticContextAccess.cpp` | capability 引用绑定及受限服务转发 |
| `src/sema/TraitChecker.h` | trait coherence/check 阶段接口 |
| `src/sema/TraitChecker.cpp` | trait 定义、impl 与约束一致性检查 |
| `src/sema/TypeResolver.h` | 类型解析、约束与泛型实例化组件的窄接口 |
| `src/sema/TypeResolver.cpp` | 类型 AST 解析、约束求解、推断物化与单态化 |
| `src/sema/OwnershipChecker.h` | ownership/borrow 阶段接口与 place 状态 |
| `src/sema/OwnershipChecker.cpp` | binding、return、match 与 loop ownership 检查 |
| `src/sema/OwnershipCheckerFunctions.cpp` | program、function 与 lambda ownership 检查入口 |
| `src/sema/OwnershipCheckerControlFlow.cpp` | block、fragment 与路径状态捕获、比较和合并 |
| `src/selector/Selector.h` | 不可变 Symbol Catalog、typed query set/terminal 与旧 selector 兼容模型 |
| `src/selector/Selector.cpp` | catalog SymbolId/ContractId/TypeId 验证、`.one()`/`.optional()` 和旧动态选择规划 |
| `src/instantiation/Instantiator.h` | 泛型实例请求、状态机和 ID 接口 |
| `src/instantiation/Instantiator.cpp` | 稳定实例 key、缓存和状态转换 |
| `src/macro/MacroProcessor.h` | 宏处理组件接口 |
| `src/macro/MacroProcessor.cpp` | 当前宏处理实现；只实现已记录能力 |

`SemanticAnalyzer` 已成为稳定 facade，`SemanticContext` 是拆分期间唯一的内部状态
所有者，`BodyAnalyzer`、`DeclarationCollector`、`ControlAnalyzer`、`TypeResolver`
和 `CompileTimeEvaluator` 是已抽取的粗粒度组件，共享纯辅助函数进入
`SemanticAnalysisSupport`。`SemanticContextAccess` 为每个组件提供独立 capability；
后续组件只能通过对应 capability 依赖 context/core，不能复制 catalog；不得只为减少
行数制造互相访问内部状态的翻译单元。

### 5.4 MoonIR

| 文件 | 主要职责 |
|---|---|
| `src/moonir/MoonIR.h` | 保持现有 include 路径兼容的 MoonIR 模型聚合头 |
| `src/moonir/MoonIRTypes.h` | 稳定引用、基础枚举、类型/声明表记录与公共 source 元数据 |
| `src/moonir/MoonIRExpressions.h` | structured statement 与 expression 模型 |
| `src/moonir/MoonIRControlFlow.h` | canonical local、cleanup、edge、block、region、scope 与 CFG 模型 |
| `src/moonir/MoonIRModule.h` | declaration、feature、module、cost、import/export、不可变 Slot 公开证据与 TypeMaterializer |
| `src/moonir/MoonIR.cpp` | MoonIR 数据结构的非内联实现 |
| `src/moonir/ControlFlowBuilder.h` | construction-only structured body 到 canonical CFG 的转换接口 |
| `src/moonir/ControlFlowBuilder.cpp` | 消费暂态 structured body，分配稳定 local/scope/block 并生成唯一 CFG |
| `src/moonir/ControlFlowBuilderBuild.cpp` | canonical CFG 构建入口、fragment/apply/resume lowering 与表达式绑定 |
| `src/moonir/ControlFlowBuilderClone.cpp` | Builder 私有的 structured AST 深度受限克隆与 capture read 重写 |
| `src/moonir/ControlFlowBuilderCloneInternal.h` | structured 克隆实现的私有跨翻译单元接口 |
| `src/moonir/ControlFlowBuilderExpressionAnalysis.cpp` | expression 中 terminal、pending control flow 与 early-exit 分析 |
| `src/moonir/ControlFlowBuilderIteratorLowering.cpp` | iterator recipe 物化与 canonical loop lowering |
| `src/moonir/ControlFlowBuilderCleanup.cpp` | cleanup obligation 排序、edge 转换与 canonical table 重排 |
| `src/moonir/Container.h` | Moon Container section、资源上限与 reader/writer 接口 |
| `src/moonir/ContainerModel.h` | 八段 canonical model 与完整容器事务 codec 接口 |
| `src/moonir/ContainerModel.cpp` | 原子容器装配、目标检查、所属包证据签发、显式依赖证据核对与 Verifier 接力 |
| `src/moonir/ContainerModelCode.cpp` | expression、operation、terminator、CFG 与 function code section 编解码 |
| `src/moonir/ContainerModelOpcodes.cpp` | code operation 与 expression 的稳定 opcode 分类映射 |
| `src/moonir/ContainerModelProjection.cpp` | concrete declaration/type/sysmeta 可达性投影 |
| `src/moonir/ContainerModelSections.cpp` | manifest、type、symbol、contract、sysmeta 与 interface section 编解码 |
| `src/moonir/ContainerModelInternal.h` | 私有 Encoder/Decoder 与跨 section 编解码辅助边界 |
| `src/moonir/Container.cpp` | M005 binary framing、对齐、SHA-256 与不可信输入验证 |
| `src/moonir/FragmentContextEffects.h` | Runtime Slot execution-context effect 推导接口 |
| `src/moonir/FragmentContextEffects.cpp` | 以 RuntimeSlot 为种子对精确 direct call graph 求最小不动点 |
| `src/moonir/Lowering.h` | typed AST 到 MoonIR 的 lowering 接口 |
| `src/moonir/Lowering.cpp` | 消费 typed facts 生成 MoonIR；不得重新推断语义 |
| `src/moonir/Sealer.h` | concrete executable body 原子封存接口 |
| `src/moonir/Sealer.cpp` | 先构造并验证全部候选 CFG，再一次性替换 structured function body |
| `src/moonir/Verifier.h` | MoonIR verifier 接口 |
| `src/moonir/Verifier.cpp` | canonical CFG 的结构、类型、block 与 terminator 不变量验证 |
| `src/moonir/VerifierControlFlow.cpp` | canonical block operation、expression、terminator 与 edge 验证 |
| `src/moonir/VerifierOwnership.cpp` | canonical CFG 的路径敏感 cleanup 与 move-only 状态数据流验证 |
| `src/moonir/VerifierExpressions.cpp` | structured expression、type 与诊断辅助验证 |
| `src/moonir/Optimizer.h` | 目标无关 MoonIR 优化接口 |
| `src/moonir/Optimizer.cpp` | 只保持 verifier 契约的 MoonIR 变换 |
| `src/moonir/Printer.h` | 文本 MoonIR 与 cost report 输出接口 |
| `src/moonir/Printer.cpp` | 确定性文本序列化和报告 |

### 5.5 codegen

| 文件 | 主要职责 |
|---|---|
| `src/codegen/CodeGenerator.h` | codegen façade、共享 lowering 状态、可保留 JIT lease 和子过程声明 |
| `src/codegen/CodeGenerator.cpp` | façade 初始化和小型共用实现 |
| `src/codegen/CodeGeneratorModule.cpp` | module 级声明收集、host/kernel 编排与验证 |
| `src/codegen/NativeOwnedResultFacts.h/.cpp` | 从封闭 MoonIR 核验并推导候选 Native v3 Ref／拥有型 Result 源码事实；不生成宿主入口或元数据行 |
| `src/codegen/NativeRefUnitFacts.h/.cpp` | 从封闭 MoonIR 推导借用 Ref／unit 源码身份并证明 v4 入口；普通构建仅验证一次性预览，内部测试路径另验证目标位置的签封产物，默认发布门禁仍关闭 |
| `src/codegen/CodeGeneratorFunctions.cpp` | canonical-only 单函数入口、状态与隐式返回 lowering |
| `src/codegen/CodeGeneratorExpressions.cpp` | 普通 expression/value lowering |
| `src/codegen/CodeGeneratorCleanup.cpp` | cleanup、ADT payload、共享/数组资源释放 |
| `src/codegen/CodeGeneratorControlFlow.cpp` | canonical typed-local CFG 的 LLVM block/local/terminator lowering；含 RuntimeSlot 同步 Copy frame、显式 context dispatch、cleanup edge 及 `return`/`?` escape |
| `src/codegen/CodeGeneratorExecution.cpp` | LLVM 生命周期、可保留 ORC JIT materialization、JIT 执行与 AOT IR 输出 |
| `src/codegen/CodeGeneratorGpu.cpp` | GPU target、buffer ABI、launch 与 code object |
| `src/codegen/CodeGeneratorIterator.cpp` | iterator recipe、pipeline、terminal lowering |
| `src/codegen/CodeGeneratorRangeAnalysis.h` | 安全索引范围证明接口 |
| `src/codegen/CodeGeneratorRangeAnalysis.cpp` | statement/expression 共用范围分析 |
| `src/codegen/CodeGeneratorRuntimeDescriptors.cpp` | 按 SymbolId 排序的 Runtime descriptor ABI v1 declaration/metadata/registry emission |
| `src/codegen/CGHelpers.h` | 无阶段所有权的 LLVM 小型辅助接口 |
| `src/codegen/CGHelpers.cpp` | codegen 辅助实现；不得持有 module 编排状态 |

新增 codegen 文件必须按 lowering concern 拆分，继续共享 `CodeGenerator` 生命周期；
不得创建第二套语义或第二个后端入口。

### 5.6 runtime

| 文件 | 主要职责 |
|---|---|
| `src/runtime/RuntimeABI.h` | versioned C-compatible Runtime ABI v1 |
| `src/runtime/RuntimeDescriptorABI.h` | 已安装的 versioned C-compatible Runtime descriptor/metadata/registry ABI v1 |
| `src/runtime/RuntimeDescriptor.h` | lease-owned registry 一次验证与精确 typed lookup 内部接口 |
| `src/runtime/RuntimeDescriptor.cpp` | descriptor 有界字段、顺序、metadata 与 callable-kind 验证 |
| `src/runtime/RuntimeFragmentABI.h` | 已安装的 Fragment factory、显式环境与 opaque activation execution thunk ABI v1 |
| `src/runtime/RuntimeFragment.h` | move-only、generation-pinned `RuntimeFragmentRef`、owned/borrowed 环境构造及精确 Slot 候选快照接口 |
| `src/runtime/RuntimeFragment.cpp` | Fragment/Slot/factory/environment 一次性验证、候选过滤、cleanup 与 lease 保持实现 |
| `src/runtime/Runtime.h` | 编译器内嵌 Runtime 的 C++ 内部接口 |
| `src/runtime/Runtime.cpp` | allocator/console/error/GPU Runtime 实现 |

ABI 头只能做向后兼容的版本化扩展。编译器便利 API、C++ 容器或 LLVM 类型不得泄漏
到这些公开 C ABI 头中。

### 5.7 tooling

| 文件 | 主要职责 |
|---|---|
| `src/tooling/AnalysisSnapshot.h` | 可保留 typed AST、package graph、symbol table、Symbol Catalog 与诊断的只读分析快照 |
| `src/tooling/AnalysisSnapshot.cpp` | package/内存 overlay 源码的 Parser、Sema、Trait 与 Ownership 前端编排 |
| `src/tooling/ReferenceIndex.h` | 编译器已解析声明引用的只读索引接口 |
| `src/tooling/ReferenceIndex.cpp` | 语义引用目标到稳定 SymbolId 的映射、排序与去重 |
| `src/tooling/SourceManager.h` | 版本化内存文档与 UTF-16 position 接口 |
| `src/tooling/SourceManager.cpp` | UTF-8 byte offset、行索引和 LSP UTF-16 position 转换 |
| `src/tooling/SymbolIndex.h` | 稳定 SymbolId、声明元数据与只读查询接口 |
| `src/tooling/SymbolIndex.cpp` | typed AST 声明、签名、package/module 身份和源码位置索引 |

## 6. 标准库、文档、示例与基准

### 6.0 双语迁移状态

英文是所有文档的默认入口。已有成对文件（如 `cli.md`/`cli.zh-CN.md`、
`features.md`/`features.zh-CN.md`、`benchmarks.md`/`benchmarks.zh-CN.md`）应保持
同一规则和版本。以下文件目前仍是单语言或中英混写，属于翻译迁移清单，不得被
误称为“已完成双语”:

| 优先级 | 当前文件 | 需要的默认英文/中文伙伴 |
|---|---|---|
| P2 | `docs/getting_started.en.md` | 仅保留短期迁移入口；正式文件为 `getting_started.md` 与 `getting_started.zh-CN.md` |

这张表是诚实的迁移状态，不是对缺失翻译的豁免。翻译完成一组文件后，应删除对应
行，并运行链接、文件库存和文档状态检查。

### 6.1 标准库

| 文件 | 主要职责 |
|---|---|
| `stdlib/luna.workspace` | 随发行版安装的标准库 workspace |
| `stdlib/luna.lock` | 标准库精确本地依赖图 |
| `stdlib/core/luna.package` | `org.luna.core` manifest |
| `stdlib/core/src/resource.luna` | Core `Clone` 资源协议 |
| `stdlib/core/src/shared.luna` | 普通名义 `Rc<T>`/`Arc<T>` 及 Drop/Clone impl |
| `stdlib/core/src/rc.luna` | `Rc::new`/`Rc::clone` 模块表面 |
| `stdlib/core/src/arc.luna` | `Arc::new`/`Arc::clone` 模块表面 |
| `stdlib/core/src/shared_runtime.luna` | 私有 Runtime ABI v1 共享单元 bridge |
| `stdlib/core/src/prelude.luna` | 核心预导入声明 |
| `stdlib/core/src/error.luna` | 核心错误协议 |
| `stdlib/core/src/option.luna` | 核心 Option ADT |
| `stdlib/core/src/result.luna` | 消费型 Core Result 取值 helper |
| `stdlib/core/src/iter.luna` | 核心 Iterator/IntoIterator 协议 |
| `stdlib/std/luna.package` | `org.luna.std` manifest |
| `stdlib/std/src/io.luna` | 标准 I/O 表面 |

### 6.2 文档

| 文件 | 主要职责 |
|---|---|
| `docs/file_guide.md` | 本仓库目录/文件职责和精确清单 |
| `docs/architecture.md` | 阶段关系、数据流和关键不变量 |
| `docs/decisions.md` | 已采用设计的压缩理由 |
| `docs/roadmap.md` | 未实现能力和阶段计划 |
| `docs/luna_0.3_design.md` | Luna 0.3 总体设计草案与已确认/待决边界 |
| `docs/luna_0.3_design.zh-CN.md` | Luna 0.3 总体设计草案的中文对应版本 |
| `docs/core_freeze.md` | Luna 0.3 核心冻结候选的英文权威范围、开放项与门禁 |
| `docs/core_freeze.zh-CN.md` | Luna 0.3 核心冻结候选的中文对应版本 |
| `docs/luna_0.3_evolution_audit.md` | 受总体设计约束的 Luna 0.3 slot/fragment 历史审计 |
| `docs/luna_0.3_evolution_audit.zh-CN.md` | Luna 0.3 历史审计的中文对应版本 |
| `docs/migration_0.2_to_0.3.md` | 0.2 至 0.3 破坏性变化登记和旧编译器迁移 corpus |
| `docs/migration_0.2_to_0.3.zh-CN.md` | 0.2 至 0.3 迁移记录的中文对应版本 |
| `docs/alpha_release.md` | 0.2.1 支持范围、限制和发布门 |
| `docs/alpha_release.zh-CN.md` | Alpha 发布说明的中文对应版本 |
| `docs/evolution.md` | EV004 C++17 宿主进化 API、对象生命周期与失败边界 |
| `docs/evolution.zh-CN.md` | EV004 宿主进化 API 的中文对应版本 |
| `docs/features.md` | 英文已实现功能导航 |
| `docs/features.zh-CN.md` | 中文已实现功能导航 |
| `docs/getting_started.en.md` | 英文构建/安装/首次运行教程 |
| `docs/getting_started.md` | 中文构建/安装/首次运行教程 |
| `docs/getting_started.zh-CN.md` | 中文构建/安装/首次运行教程的规范命名 |
| `docs/windows_build.md` | Windows UCRT64 专项构建 |
| `docs/cli.md` | 英文 CLI/REPL 命令参考 |
| `docs/cli.zh-CN.md` | 中文 CLI/REPL 命令参考 |
| `docs/packages.md` | package/module/workspace/lock 当前实现 |
| `docs/standard_library.md` | 标准库职责和表面 |
| `docs/compile_time.md` | constexpr、概念和静态反射 |
| `docs/versioning.md` | metadata selector/version selection |
| `docs/versioning.zh-CN.md` | metadata selector/version selection 的中文对应版本 |
| `docs/fragments.md` | slot/fragment/CPS/plugin 当前边界 |
| `docs/iterators.md` | iterator protocol、recipe 和 ownership |
| `docs/heterogeneous_compute.md` | GPU target/runtime backend/硬件边界 |
| `docs/runtime_abi.md` | Runtime ABI v1 说明 |
| `docs/testing.md` | 测试层级、命令和发布门 |
| `docs/benchmarks.md` | 英文 benchmark 方法和结果边界 |
| `docs/benchmarks.zh-CN.md` | 中文 benchmark 方法和结果边界 |
| `docs/reference/README.md` | 参考文档入口和权威顺序 |
| `docs/reference/documentation_rules.md` | 文档状态、事实类别和维护规则 |
| `docs/reference/semantic_baseline_0.2.md` | 0.2 Alpha 冻结语义基线 |
| `docs/reference/type_system.md` | 规范类型形成、关系和 ownership |
| `docs/reference/builtin_types.md` | 内置/内部类型逐项清单 |
| `docs/reference/error_model.md` | 错误、panic、Result 和清理契约 |

### 6.3 示例与 benchmark

`examples/*.luna` 每个文件只演示其文件名对应的单一语言主题；带 `_invalid` 的文件
演示诊断。`examples/full_showcase/` 是唯一允许组合大部分 Alpha 表面的完整示例，
其 `foundation` 是库 package，`app` 是消费者 package。

`benchmarks/compiled_fragment/` 是真实的两包产物对比工作负载；
`compiled_fragment_benchmark.cpp/.h` 复用 `moonir-canonical-test` 的编译器链接，提供
显式计时模式和默认 O0／O2／O3 非计时正确性及缓存／配置检查，独立 CMake 脚本只
验证 v2 配置／来源与每配置 81 个样本，不设延迟阈值。

`benchmarks/luna_cpu_*.luna` 分别提供命名操作的 Luna CPU 工作负载；
`cpp23_cpu_suite.cpp` 是对照实现，`cpp23_allocation_support.cpp` 通过非 LTO
翻译单元边界保持分配调用可观察；`luna_gpu_vector.luna` 与
`cpp23_hip_vector.cpp` 是 GPU 对照；三个 `run_*.sh` 只负责可复现构建、采样和报告。
`tools/benchmark_heterogeneous.sh` 是异构 benchmark 的开发者入口，不构成 CI 门禁。

## 7. 测试文件规则

| 文件类别 | 主要职责 |
|---|---|
| `tests/*.cmake` | 启动编译器/产物、检查退出状态、诊断、IR、ABI 或输出 |
| `tests/runtime_abi_c_compile.c` | 证明公开 Runtime ABI 头可由 C 编译 |
| `tests/runtime_abi_test.cpp` | Runtime ABI v1 行为与兼容性 |
| `tests/runtime_descriptor_test.cpp` | Runtime descriptor ABI v1 验证、精确 typed lookup 与 fail-closed 边界 |
| `tests/runtime_fragment_test.cpp` | Runtime Fragment descriptor、名义 Slot 校验、显式环境 cleanup 与 generation lease 生命周期 |
| `tests/moonir_canonical_runtime_slot_container_test.cpp` | 真实 verified Moon Container 的本包 Slot publication、生成 Fragment factory／dispatch、None／One 与逃逸；缺失／伪造公开事实的拒绝 |
| `tests/moonir_canonical_cross_package_container_test.cpp` | 所属包独立产物签发不可变 Slot 公开证据、显式消费者验证与拒绝边界、字节一致的 roundtrip、跨 generation 的真实 None／One 派发 |
| `tests/runtime_fragment_concurrency_test.cpp` | 显式握手的并发宿主发布／分派、Runtime 销毁后 pinned context 与最终 lease 清理；实现和测试一同插桩 |
| `tests/runtime_fragment_benchmark.cmake` | 交错成本探针的 CSV／构建身份／独立采样顺序与精确计数检查，不用 ns/op 判定成败 |
| `tests/runtime_fragment_affinity.cmake` | 平台 CI 的只读允许 CPU 查询、测量线程固定正确性冒烟及不允许／不支持请求拒绝；不改变默认 CTest 或生产 Runtime API |
| `tests/compiled_fragment_benchmark.cmake` | 真实两包编译产物对比探针每配置 81 样本顺序、调用数／checksum、v2 配置／来源与产物身份、CLI 拒绝检查，无计时阈值 |
| `tests/compiled_fragment_probe_protocol.cmake` | 纯记录／排列调度校验、共同来源与产物一致性，不启动程序或写采样文件 |
| `tests/compiled_fragment_pinned_protocol.cmake` | 独立固定线程原始记录的控制器摘要、CPU／group／scope 身份及共享样本检查；不接入旧 bundle |
| `tests/compiled_fragment_pinned_protocol_test.cmake` | 默认仅用合成记录核对 LF／CRLF、固定／默认模式互斥及损坏 metadata／样本拒绝；不运行计时或固定线程 |
| `tests/compiled_fragment_pinned_series.cmake` | 显式 CPU 的独立固定序列，复用配置排列，全部全新进程校验后归档封闭目录并绑定源码／控制器身份；失败不回退 |
| `tests/compiled_fragment_pinned_bundle.cmake` | 从可信显式入口选择共享私有 reader 的固定模式，只读验收原始／合并映射、字节摘要和 CPU／scope／来源，不执行归档代码 |
| `tests/compiled_fragment_pinned_bundle_test.cmake` | 1／2／10 轮合成固定目录的只读、模式隔离、损坏／重新摘要记录拒绝及失败采样不发布门禁 |
| `tests/compiled_fragment_pinned_fixture.cmake` | 固定原始记录／bundle 门禁共用的合成 fixture，不运行探针或系统亲和性操作 |
| `benchmarks/fragment_thread_affinity.h` | 原生和编译探针共用的只读 CPU 能力查询、显式线程固定与样本边界回读；固定记录单独绑定控制器摘要，不属于生产 Runtime API |
| `tests/compiled_fragment_series.cmake` | 显式启动全新测量进程，以全部排列平衡组内顺序，全部校验后归档原始记录、合并样本和字节摘要 manifest |
| `tests/compiled_fragment_series_protocol_test.cmake` | 默认非计时的合成记录正例、调度平衡与损坏记录／既有目录拒绝门禁 |
| `tests/compiled_fragment_bundle.cmake` | 只读验收解包后的 v1 bundle，检查来源、实际字节摘要与原始／合并样本的精确映射，可显式固定预期提交／manifest 摘要 |
| `tests/compiled_fragment_bundle_test.cmake` | 构建目录中的合成文件夹具、只读性与缺失／损坏／重新摘要的错误记录拒绝测试，不启动计时程序 |
| `tests/compiled_fragment_probe_fixture.cmake` | 记录协议、离线 bundle 及可迁移证据测试共用的合成零时延记录／文件夹具构造器，不运行 JIT |
| `tests/compiled_fragment_evidence_test.cmake` | 合成证据包迁移、原始观测不变、既有目录及不安全路径／损坏数据拒绝、包内脚本不执行门禁 |
| `tools/compiled_fragment_pinned_evidence.cmake` | 显式固定证据字节检查入口，复用私有核心但拒绝默认协议，不执行归档源码或重复协议验收 |
| `tools/package_compiled_fragment_pinned_evidence.cmake` | 显式固定证据导出入口，封闭保存 17 份校验源码及原 bundle，控制器／固定 reader 可迁移，旧证据格式不变 |
| `tests/compiled_fragment_summary_test.cmake` | 默认／固定汇总共用的合成门禁，复用 Python 3.8+，检查进程聚合、小数统计、只读性、模式隔离、固定身份及损坏记录拒绝，不启动计时程序 |
| `tools/summarize_compiled_fragment_bundle.py` | 显式选择可信默认／固定 reader，以独立报告协议只读输出进程及配置统计，保留 scope，不自动识别模式、不执行归档代码、不作性能批准 |
| `tests/runtime_gpu_error_test.cpp` | GPU/runtime 错误快照行为 |
| `tests/analysis_protocol.cmake` | `luna.analysis` v1 JSONL envelope、声明记录与 byte span 回归 |
| `tests/analysis_snapshot_test.cpp` | 内存/路径分析、部分失败状态与 frontend 生命周期回归 |
| `tests/builtin_types_test.cpp` | 预定义类型 singleton、TypeId、formation、布局与 C ABI 交叉验证 |
| `tests/source_manager_test.cpp` | 内存文档版本、Unicode 和 CRLF 回归 |
| `tests/symbol_catalog_test.cpp` | typed catalog 身份、cardinality terminal、排列不变量与失败封闭回归 |
| `tests/moonir_canonical*_test.cpp` | 同一 canonical 测试可执行文件的分域翻译单元；分别覆盖 CFG、iterator、closure、sealing、pipeline 与容器边界 |
| `tests/fixtures/*.luna` | 单主题源码输入；断言必须留在调用它的 CMake 脚本 |
| `tests/fixtures/repl_session.txt` | REPL 标准输入 transcript |
| `tests/repl_worker_process_tree.cpp` | REPL worker 后代/有界回收、进程局部状态隔离与预热输入延迟 helper |
| `tests/fixtures/packages/**` | 文件顺序、package header、export 和聚合诊断输入 |
| `tests/fixtures/workspaces/**` | workspace/lock/manifest 和依赖图输入 |

顶层测试脚本的测试名就是其职责。`semantic_regressions.cmake` 是语言正负例总表；
其他脚本分别锁定 AOT/JIT、MoonIR、package、runtime、GPU、fragment、iterator、
install 或 release 边界。一个新测试若只需加入现有矩阵，应扩展现有脚本；只有新的
运行环境、产物类型或独立 ABI 边界才新增顶层脚本。

## 8. 精确文件清单

下列清单由 `luna.file-guide-inventory` 校验。每个条目继承上文最近的目录或文件
规则；清单本身只证明覆盖，不重复语义说明。构建树、Git 内部文件和被 `.gitignore`
排除的生成产物不属于清单。

<!-- FILE_INVENTORY_BEGIN -->
- `.github/workflows/linux-ci.yml`
- `.github/workflows/macos-ci.yml`
- `.github/workflows/release-evidence.yml`
- `.github/workflows/release.yml`
- `.github/workflows/windows-ci.yml`
- `.github/workflows/windows-jit-relocation.yml`
- `.gitattributes`
- `.gitignore`
- `CHANGELOG.md`
- `CMakeLists.txt`
- `LICENSE-APACHE`
- `LICENSE-MIT`
- `README.md`
- `README.zh-CN.md`
- `VERSION`
- `benchmarks/cpp23_allocation_support.cpp`
- `benchmarks/cpp23_cpu_suite.cpp`
- `benchmarks/cpp23_hip_vector.cpp`
- `benchmarks/luna_cpu_allocation.luna`
- `benchmarks/luna_cpu_arithmetic.luna`
- `benchmarks/luna_cpu_array.luna`
- `benchmarks/luna_cpu_array_scan.luna`
- `benchmarks/luna_cpu_bitmix.luna`
- `benchmarks/luna_cpu_branch.luna`
- `benchmarks/luna_cpu_calls.luna`
- `benchmarks/luna_cpu_nested.luna`
- `benchmarks/luna_cpu_reduction.luna`
- `benchmarks/luna_gpu_vector.luna`
- `benchmarks/package_source.sh`
- `benchmarks/runtime_fragment_benchmark.cpp`
- `benchmarks/compiled_fragment_benchmark.cpp`
- `benchmarks/compiled_fragment_benchmark.h`
- `benchmarks/fragment_thread_affinity.h`
- `benchmarks/compiled_fragment/host/luna.package`
- `benchmarks/compiled_fragment/host/src/effects.luna`
- `benchmarks/compiled_fragment/luna.lock`
- `benchmarks/compiled_fragment/luna.workspace`
- `benchmarks/compiled_fragment/plugin/luna.package`
- `benchmarks/compiled_fragment/plugin/src/effects.luna`
- `benchmarks/run_basic_benchmark.sh`
- `benchmarks/run_cpu_comparison.sh`
- `benchmarks/run_rocm_cpp23_comparison.sh`
- `docs/alpha_release.md`
- `docs/alpha_release.zh-CN.md`
- `docs/architecture.md`
- `docs/architecture.zh-CN.md`
- `docs/benchmarks.md`
- `docs/benchmarks.zh-CN.md`
- `docs/canonical_cfg_remaining_tasks.md`
- `docs/cli.md`
- `docs/cli.zh-CN.md`
- `docs/compile_time.md`
- `docs/compile_time.zh-CN.md`
- `docs/decisions.md`
- `docs/decisions.zh-CN.md`
- `docs/evolution.md`
- `docs/evolution.zh-CN.md`
- `docs/features.md`
- `docs/features.zh-CN.md`
- `docs/file_guide.md`
- `docs/file_guide.zh-CN.md`
- `docs/fragments.md`
- `docs/effenv_experiment.zh-CN.md`
- `docs/fragments.zh-CN.md`
- `docs/getting_started.en.md`
- `docs/getting_started.md`
- `docs/getting_started.zh-CN.md`
- `docs/heterogeneous_compute.md`
- `docs/heterogeneous_compute.zh-CN.md`
- `docs/iterators.md`
- `docs/iterators.zh-CN.md`
- `docs/luna_0.3_design.md`
- `docs/luna_0.3_design.zh-CN.md`
- `docs/slot_fragment_runtime_plan.md`
- `docs/slot_fragment_runtime_plan.zh-CN.md`
- `docs/slot_fragment_contract.md`
- `docs/slot_fragment_contract.zh-CN.md`
- `docs/luna_0.3_evolution_audit.md`
- `docs/luna_0.3_evolution_audit.zh-CN.md`
- `docs/migration_0.2_to_0.3.md`
- `docs/migration_0.2_to_0.3.zh-CN.md`
- `docs/packages.md`
- `docs/packages.zh-CN.md`
- `docs/reference/README.md`
- `docs/reference/README.zh-CN.md`
- `docs/reference/builtin_types.md`
- `docs/reference/builtin_types.zh-CN.md`
- `docs/reference/documentation_rules.md`
- `docs/reference/documentation_rules.zh-CN.md`
- `docs/reference/error_model.md`
- `docs/reference/error_model.zh-CN.md`
- `docs/reference/semantic_baseline_0.2.md`
- `docs/reference/semantic_baseline_0.2.zh-CN.md`
- `docs/reference/type_system.md`
- `docs/reference/type_system.zh-CN.md`
- `docs/roadmap.md`
- `docs/roadmap.zh-CN.md`
- `docs/runtime_abi.md`
- `docs/runtime_abi.zh-CN.md`
- `docs/standard_library.md`
- `docs/standard_library.zh-CN.md`
- `docs/testing.md`
- `docs/testing.zh-CN.md`
- `docs/versioning.md`
- `docs/versioning.zh-CN.md`
- `docs/windows_build.md`
- `docs/windows_build.zh-CN.md`
- `examples/.gitignore`
- `examples/adt.luna`
- `examples/adt_error.luna`
- `examples/basic.luna`
- `examples/closure.luna`
- `examples/compile_time.luna`
- `examples/ffi.luna`
- `examples/fragment_multishot_free_invalid.luna`
- `examples/fragment_multishot_invalid.luna`
- `examples/fragments.luna`
- `examples/full_showcase/README.md`
- `examples/full_showcase/app/luna.package`
- `examples/full_showcase/app/src/foreign.luna`
- `examples/full_showcase/app/src/main.luna`
- `examples/full_showcase/foundation/luna.package`
- `examples/full_showcase/foundation/src/algorithms.luna`
- `examples/full_showcase/foundation/src/device.luna`
- `examples/full_showcase/foundation/src/dispatch.luna`
- `examples/full_showcase/foundation/src/effects.luna`
- `examples/full_showcase/foundation/src/model.luna`
- `examples/full_showcase/luna.lock`
- `examples/full_showcase/luna.workspace`
- `examples/generic.luna`
- `examples/heap.luna`
- `examples/heterogeneous`
- `examples/heterogeneous.luna`
- `examples/heterogeneous_inflight_invalid.luna`
- `examples/heterogeneous_move_event.luna`
- `examples/heterogeneous_unawaited_invalid.luna`
- `examples/heterogeneous_versioned.luna`
- `examples/inference.luna`
- `examples/inference_error.luna`
- `examples/meta_select.luna`
- `examples/minimal.luna`
- `examples/operators.luna`
- `examples/print.luna`
- `examples/test.luna`
- `examples/test2.luna`
- `examples/trait_versioned_nominal.luna`
- `examples/trait_versioning.luna`
- `examples/trait_versioning_incomplete_invalid.luna`
- `examples/trait_versioning_invalid.luna`
- `examples/versioning.luna`
- `examples/versioning_invalid.luna`
- `src/Version.h`
- `src/codegen/CGHelpers.cpp`
- `src/codegen/CGHelpers.h`
- `src/codegen/CodeGenerator.cpp`
- `src/codegen/CodeGeneratorCalls.cpp`
- `src/codegen/CodeGeneratorCanonicalCleanup.cpp`
- `src/codegen/CodeGenerator.h`
- `src/codegen/CodeGeneratorCleanup.cpp`
- `src/codegen/CodeGeneratorControlFlow.cpp`
- `src/codegen/CodeGeneratorExecution.cpp`
- `src/codegen/CodeGeneratorExpressions.cpp`
- `src/codegen/CodeGeneratorFunctions.cpp`
- `src/codegen/CodeGeneratorGpu.cpp`
- `src/codegen/CodeGeneratorGpuRuntime.cpp`
- `src/codegen/CodeGeneratorIterator.cpp`
- `src/codegen/CodeGeneratorIteratorTerminals.cpp`
- `src/codegen/CodeGeneratorModule.cpp`
- `src/codegen/NativeOwnedResultFacts.cpp`
- `src/codegen/NativeOwnedResultFacts.h`
- `src/codegen/NativeRefUnitFacts.cpp`
- `src/codegen/NativeRefUnitFacts.h`
- `src/codegen/CodeGeneratorOwnershipExpressions.cpp`
- `src/codegen/CodeGeneratorRangeAnalysis.cpp`
- `src/codegen/CodeGeneratorRangeAnalysis.h`
- `src/codegen/CodeGeneratorRuntimeDescriptors.cpp`
- `src/core/Ownership.h`
- `src/core/SysMeta.h`
- `src/core/StableIdentity.h`
- `src/core/EffectRequirements.h`
- `src/core/TypeIdentity.h`
- `src/core/TypeLayout.cpp`
- `src/core/TypeLayout.h`
- `src/core/TypeRelations.cpp`
- `src/core/TypeRelations.h`
- `src/core/TypeSystem.h`
- `src/diagnostics/Diagnostic.h`
- `src/driver/AotLinker.cpp`
- `src/driver/AotLinker.h`
- `src/driver/CommandLine.cpp`
- `src/driver/CommandLine.h`
- `src/driver/CompilerPipeline.cpp`
- `src/driver/CompilerPipeline.h`
- `src/driver/Driver.cpp`
- `src/driver/DriverInternal.h`
- `src/driver/DriverSupport.cpp`
- `src/driver/Driver.h`
- `src/driver/MoonGeneration.cpp`
- `src/driver/MoonGeneration.h`
- `src/driver/NativeArtifact.cpp`
- `src/driver/NativeArtifactLoading.cpp`
- `src/driver/NativeArtifactInternal.h`
- `src/driver/NativeArtifact.h`
- `src/driver/NativeGeneration.cpp`
- `src/driver/NativeGeneration.h`
- `src/driver/Repl.cpp`
- `src/driver/Repl.h`
- `src/driver/ReplExecution.cpp`
- `src/driver/ReplProcess.cpp`
- `src/driver/ReplProcess.h`
- `src/driver/ReplProtocol.cpp`
- `src/driver/ReplProtocol.h`
- `src/driver/ReplTiming.cpp`
- `src/driver/ReplTiming.h`
- `src/driver/ReplTransport.cpp`
- `src/driver/ReplTransport.h`
- `src/driver/ReplWorker.cpp`
- `src/instantiation/Instantiator.cpp`
- `src/instantiation/Instantiator.h`
- `src/lexer/Lexer.cpp`
- `src/lexer/Lexer.h`
- `src/lexer/Token.h`
- `src/macro/MacroProcessor.cpp`
- `src/macro/MacroProcessor.h`
- `src/main.cpp`
- `src/moonir/ControlFlowBuilder.cpp`
- `src/moonir/ControlFlowBuilderBuild.cpp`
- `src/moonir/ControlFlowBuilderClone.cpp`
- `src/moonir/ControlFlowBuilderCloneInternal.h`
- `src/moonir/ControlFlowBuilderExpressions.cpp`
- `src/moonir/ControlFlowBuilderExpressionAnalysis.cpp`
- `src/moonir/ControlFlowBuilder.h`
- `src/moonir/ControlFlowBuilderIterators.cpp`
- `src/moonir/ControlFlowBuilderIteratorLowering.cpp`
- `src/moonir/ControlFlowBuilderTerminals.cpp`
- `src/moonir/ControlFlowBuilderCleanup.cpp`
- `src/moonir/Container.cpp`
- `src/moonir/Container.h`
- `src/moonir/ContainerModel.cpp`
- `src/moonir/ContainerModelCode.cpp`
- `src/moonir/ContainerModelOpcodes.cpp`
- `src/moonir/ContainerModelProjection.cpp`
- `src/moonir/ContainerModelSections.cpp`
- `src/moonir/ContainerModelInternal.h`
- `src/moonir/ContainerModel.h`
- `src/moonir/FragmentContextEffects.cpp`
- `src/moonir/FragmentContextEffects.h`
- `src/moonir/Lowering.cpp`
- `src/moonir/LoweringDeclarations.cpp`
- `src/moonir/LoweringExpressions.cpp`
- `src/moonir/Lowering.h`
- `src/moonir/MoonIR.cpp`
- `src/moonir/MoonIR.h`
- `src/moonir/MoonIRTypes.h`
- `src/moonir/MoonIRExpressions.h`
- `src/moonir/MoonIRControlFlow.h`
- `src/moonir/MoonIRModule.h`
- `src/moonir/Optimizer.cpp`
- `src/moonir/Optimizer.h`
- `src/moonir/Printer.cpp`
- `src/moonir/Printer.h`
- `src/moonir/Sealer.cpp`
- `src/moonir/Sealer.h`
- `src/moonir/Verifier.cpp`
- `src/moonir/VerifierControlFlow.cpp`
- `src/moonir/VerifierOwnership.cpp`
- `src/moonir/Verifier.h`
- `src/moonir/VerifierInternal.h`
- `src/moonir/VerifierModule.cpp`
- `src/moonir/VerifierStructured.cpp`
- `src/moonir/VerifierExpressions.cpp`
- `src/package/Package.cpp`
- `src/package/Package.h`
- `src/package/PackageManager.cpp`
- `src/package/PackageParsing.cpp`
- `src/package/PackageParsingInternal.h`
- `src/package/PackageManager.h`
- `src/parser/AST.h`
- `src/parser/Parser.cpp`
- `src/parser/ParserEffects.cpp`
- `src/parser/ParserExpressions.cpp`
- `src/parser/Parser.h`
- `src/parser/ParserStatements.cpp`
- `src/parser/ParserTypes.cpp`
- `src/runtime/Evolution.h`
- `src/runtime/MoonRuntime.cpp`
- `src/runtime/MoonRuntime.h`
- `src/runtime/NativeArtifactABI.h`
- `src/runtime/RuntimeDescriptor.cpp`
- `src/runtime/RuntimeDescriptor.h`
- `src/runtime/RuntimeDescriptorABI.h`
- `src/runtime/RuntimeFragment.cpp`
- `src/runtime/RuntimeFragment.h`
- `src/runtime/RuntimeFragmentABI.h`
- `src/runtime/Runtime.cpp`
- `src/runtime/RuntimeGpu.cpp`
- `src/runtime/Runtime.h`
- `src/runtime/RuntimeABI.h`
- `src/selector/Selector.cpp`
- `src/selector/Selector.h`
- `src/sema/BodyAnalyzer.cpp`
- `src/sema/BodyAnalyzerCalls.cpp`
- `src/sema/BodyAnalyzerExpressions.cpp`
- `src/sema/BodyAnalyzer.h`
- `src/sema/BodyAnalyzerInternal.h`
- `src/sema/BodyAnalyzerIntrinsics.cpp`
- `src/sema/BodyAnalyzerMemberCalls.cpp`
- `src/sema/BodyAnalyzerStatements.cpp`
- `src/sema/BodyAnalyzerPatterns.cpp`
- `src/sema/BodyAnalyzerClosures.cpp`
- `src/sema/BodyAnalyzerEffects.cpp`
- `src/sema/CompileTimeEvaluator.cpp`
- `src/sema/CompileTimeEvaluator.h`
- `src/sema/CompileTimeConstEvaluator.cpp`
- `src/sema/CompileTimeSelectorEvaluator.cpp`
- `src/sema/ControlAnalyzer.cpp`
- `src/sema/ControlAnalyzer.h`
- `src/sema/DeclarationCollector.cpp`
- `src/sema/DeclarationCollector.h`
- `src/sema/Inference.h`
- `src/sema/OwnershipChecker.cpp`
- `src/sema/OwnershipCheckerFunctions.cpp`
- `src/sema/OwnershipCheckerControlFlow.cpp`
- `src/sema/OwnershipCheckerExpressions.cpp`
- `src/sema/OwnershipChecker.h`
- `src/sema/OwnershipCheckerState.cpp`
- `src/sema/PredefinedTypes.cpp`
- `src/sema/PredefinedTypes.h`
- `src/sema/SemanticAnalysisSupport.h`
- `src/sema/SemanticAnalyzer.cpp`
- `src/sema/SemanticAnalyzer.h`
- `src/sema/SemanticContext.cpp`
- `src/sema/SemanticContextDelegation.cpp`
- `src/sema/SemanticContext.h`
- `src/sema/SemanticContextAccess.cpp`
- `src/sema/SemanticContextAccess.h`
- `src/sema/SymbolTable.cpp`
- `src/sema/SymbolTable.h`
- `src/sema/TraitChecker.cpp`
- `src/sema/TraitChecker.h`
- `src/sema/TypeResolver.cpp`
- `src/sema/TypeResolver.h`
- `src/sema/TypeResolverMonomorphization.cpp`
- `src/sema/TypeSystem.cpp`
- `src/sema/TypeSystem.h`
- `src/tooling/SourceManager.cpp`
- `src/tooling/SourceManager.h`
- `src/tooling/AnalysisSnapshot.cpp`
- `src/tooling/AnalysisSnapshot.h`
- `src/tooling/ReferenceIndex.cpp`
- `src/tooling/ReferenceIndex.h`
- `src/tooling/SymbolIndex.cpp`
- `src/tooling/SymbolIndex.h`
- `stdlib/core/luna.package`
- `stdlib/core/src/arc.luna`
- `stdlib/core/src/error.luna`
- `stdlib/core/src/iter.luna`
- `stdlib/core/src/option.luna`
- `stdlib/core/src/prelude.luna`
- `stdlib/core/src/rc.luna`
- `stdlib/core/src/result.luna`
- `stdlib/core/src/resource.luna`
- `stdlib/core/src/shared.luna`
- `stdlib/core/src/shared_runtime.luna`
- `stdlib/luna.lock`
- `stdlib/luna.workspace`
- `stdlib/std/luna.package`
- `stdlib/std/src/io.luna`
- `tests/aot_runtime_boundary.cmake`
- `tests/analysis_protocol.cmake`
- `tests/analysis_snapshot_test.cpp`
- `tests/effect_requirements_test.cpp`
- `tests/effenv_one_shot.cmake`
- `tests/fixtures/effenv_forwarding.luna`
- `tests/fixtures/effenv_one_shot.luna`
- `tests/aot_package_fixture.cmake`
- `tests/benchmark_package_smoke.cmake`
- `tests/builtin_types_test.cpp`
- `tests/control_flow_aot.cmake`
- `tests/core_surface.cmake`
- `tests/core_option.cmake`
- `tests/core_result.cmake`
- `tests/symbol_catalog_test.cpp`
- `tests/diagnostic_protocol.cmake`
- `tests/external_fragment_dispatch.cmake`
- `tests/ffi_aot.cmake`
- `tests/file_guide_inventory.cmake`
- `tests/luna_0_3_design_contract.cmake`
- `tests/migration_0_2_baseline.cmake`
- `tests/shadow_identity.cmake`
- `tests/fixtures/aot_runtime_boundary.luna`
- `tests/fixtures/apply_contract_checked_eagerly_invalid.luna`
- `tests/fixtures/anonymous_record_duplicate_invalid.luna`
- `tests/fixtures/anonymous_record_owned_field.luna`
- `tests/fixtures/anonymous_record_partial_move_invalid.luna`
- `tests/fixtures/anonymous_records.luna`
- `tests/fixtures/array_layout_overflow_invalid.luna`
- `tests/fixtures/array_length_overflow_invalid.luna`
- `tests/fixtures/array_move_element_invalid.luna`
- `tests/fixtures/comparison_non_numeric_invalid.luna`
- `tests/fixtures/comparison_operators.luna`
- `tests/fixtures/concept_not_satisfied_invalid.luna`
- `tests/fixtures/concepts.luna`
- `tests/fixtures/constexpr_nonconstant.luna`
- `tests/fixtures/context_abort_after_resume_invalid.luna`
- `tests/fixtures/context_abort_leaks_local_invalid.luna`
- `tests/fixtures/context_abort_ownership_mismatch_invalid.luna`
- `tests/fixtures/context_abort_preserves_outer_resource.luna`
- `tests/fixtures/context_continuation_return_invalid.luna`
- `tests/fixtures/context_continuation_return_valid.luna`
- `tests/fixtures/context_continuation_try_cleanup_valid.luna`
- `tests/fixtures/context_linear_guard.luna`
- `tests/fixtures/context_missing_control_invalid.luna`
- `tests/fixtures/context_partial_resume_invalid.luna`
- `tests/fixtures/context_return_ends_fragment_valid.luna`
- `tests/fixtures/core_option_app/luna.package`
- `tests/fixtures/core_option_app/src/main.luna`
- `tests/fixtures/core_result_app/luna.package`
- `tests/fixtures/core_result_app/src/main.luna`
- `tests/fixtures/core_surface_app/luna.package`
- `tests/fixtures/core_surface_app/src/main.luna`
- `tests/fixtures/drop_intrinsic.luna`
- `tests/fixtures/dynamic_apply_static_slot_invalid.luna`
- `tests/fixtures/dynamic_candidate_contract_mismatch_invalid.luna`
- `tests/fixtures/dynamic_fragments.luna`
- `tests/fixtures/dynamic_fragments_many.luna`
- `tests/fixtures/dynamic_fragments_many_capture_invalid.luna`
- `tests/fixtures/dynamic_select_0_2.luna`
- `tests/fixtures/dynamic_select_removed_invalid.luna`
- `tests/fixtures/runtime_retention_descriptor.luna`
- `tests/fixtures/runtime_fragment_container/host/luna.package`
- `tests/fixtures/runtime_fragment_container/host/src/effects.luna`
- `tests/fixtures/runtime_fragment_container/luna.lock`
- `tests/fixtures/runtime_fragment_container/luna.workspace`
- `tests/fixtures/runtime_fragment_container/plugin/luna.package`
- `tests/fixtures/runtime_fragment_container/plugin/src/effects.luna`
- `tests/fixtures/runtime_slot_cost.luna`
- `tests/fixtures/enum_match.luna`
- `tests/fixtures/enum_match_arity_invalid.luna`
- `tests/fixtures/enum_match_duplicate_invalid.luna`
- `tests/fixtures/enum_match_non_exhaustive_invalid.luna`
- `tests/fixtures/enum_match_resource.luna`
- `tests/fixtures/exported_fragment_move_only_environment_invalid.luna`
- `tests/fixtures/exported_fragment_private_slot_invalid.luna`
- `tests/fixtures/exported_fragment_runtime.luna`
- `tests/fixtures/exported_slot_move_only_invalid.luna`
- `tests/fixtures/external_fragment_dispatch.luna`
- `tests/fixtures/ffi_generic_invalid.luna`
- `tests/fixtures/ffi_owning_return.luna`
- `tests/fixtures/ffi_owning_return_ignored_invalid.luna`
- `tests/fixtures/ffi_owning_return_type_invalid.luna`
- `tests/fixtures/ffi_result_boundary_invalid.luna`
- `tests/fixtures/ffi_unsupported_abi_invalid.luna`
- `tests/fixtures/ffi_unsupported_type_invalid.luna`
- `tests/fixtures/fragment_contracts.luna`
- `tests/fixtures/fragment_nested_continuation.luna`
- `tests/fixtures/fragment_nested_discard.luna`
- `tests/fixtures/exported_fragment_dynamic_body_invalid.luna`
- `tests/fixtures/exported_fragment_dynamic_call_invalid.luna`
- `tests/fixtures/exported_fragment_unused_body_invalid.luna`
- `tests/fixtures/exported_fragment_static_body.luna`
- `tests/fixtures/exported_fragment_ownership.luna`
- `tests/fixtures/exported_fragment_ownership_leak_invalid.luna`
- `tests/fixtures/fragment_static_dynamic_body.luna`
- `tests/fixtures/fragment_static_mutual_recursion_invalid.luna`
- `tests/fixtures/fragment_static_recursion_invalid.luna`
- `tests/fixtures/fragment_environment_arity_invalid.luna`
- `tests/fixtures/fragment_explicit_environment.luna`
- `tests/fixtures/fragment_implicit_capture_invalid.luna`
- `tests/fixtures/fragment_owned_environment.luna`
- `tests/fixtures/fragment_owned_environment_move.luna`
- `tests/fixtures/fragment_owned_environment_move_invalid.luna`
- `tests/fixtures/fragment_linear_environment_invalid.luna`
- `tests/fixtures/fragment_environment_partial_init_cleanup.luna`
- `tests/fixtures/fragment_environment_usage_modifier_invalid.luna`
- `tests/fixtures/fragment_return_value_invalid.luna`
- `tests/fixtures/generic_argument_count_invalid.luna`
- `tests/fixtures/generic_body_cloning.luna`
- `tests/fixtures/generic_instance_reuse.luna`
- `tests/fixtures/heterogeneous_bulk_transfer.luna`
- `tests/fixtures/heterogeneous_bulk_transfer_invalid.luna`
- `tests/fixtures/gpu_negative_literal_invalid.luna`
- `tests/fixtures/interceptor_resume_invalid.luna`
- `tests/fixtures/interceptor_return_cleanup_valid.luna`
- `tests/fixtures/invalid_export.luna`
- `tests/fixtures/inline_where_not_satisfied_invalid.luna`
- `tests/fixtures/iterator_count_move_only_invalid.luna`
- `tests/fixtures/iterator_closure_callback.luna`
- `tests/fixtures/iterator_filter_move_only_owning_invalid.luna`
- `tests/fixtures/iterator_fold_accumulator_borrow_invalid.luna`
- `tests/fixtures/iterator_fold_accumulator_ignored_invalid.luna`
- `tests/fixtures/iterator_fold_accumulator_linear_invalid.luna`
- `tests/fixtures/iterator_fold_accumulator_move_invalid.luna`
- `tests/fixtures/iterator_fold_move_only_invalid.luna`
- `tests/fixtures/iterator_for_each_move_only_invalid.luna`
- `tests/fixtures/iterator_map_move_only_input_invalid.luna`
- `tests/fixtures/iterator_map_type_invalid.luna`
- `tests/fixtures/iterator_materialized.luna`
- `tests/fixtures/iterator_materialized_borrow_invalid.luna`
- `tests/fixtures/iterator_materialized_linear_source_invalid.luna`
- `tests/fixtures/iterator_materialized_move_only.luna`
- `tests/fixtures/into_iter_diagnostic_clean.luna`
- `tests/fixtures/integer_literal_boundaries.luna`
- `tests/fixtures/integer_literal_ranges_invalid.luna`
- `tests/fixtures/integer_literal_token_overflow_invalid.luna`
- `tests/fixtures/iterator_materialized_source_use_after_invalid.luna`
- `tests/fixtures/iterator_materialized_twice_invalid.luna`
- `tests/fixtures/iterator_move_only_array.luna`
- `tests/fixtures/iterator_move_only_array_use_after_invalid.luna`
- `tests/fixtures/iterator_mut_borrow_conflict_invalid.luna`
- `tests/fixtures/iterator_pipeline.luna`
- `tests/fixtures/iterator_slice.luna`
- `tests/fixtures/iterator_terminal_use_after_invalid.luna`
- `tests/fixtures/jit_aot_parity.luna`
- `tests/fixtures/kernel_host_effects_invalid.luna`
- `tests/fixtures/kernel_unused.luna`
- `tests/fixtures/lambda_capture_copy.luna`
- `tests/fixtures/lambda_capture_affine_move.luna`
- `tests/fixtures/lambda_capture_affine_use_after_move.luna`
- `tests/fixtures/lambda_capture_affine_invalid.luna`
- `tests/fixtures/lambda_capture_borrowed_invalid.luna`
- `tests/fixtures/lambda_capture_multiple.luna`
- `tests/fixtures/lambda_capture_param_shadow.luna`
- `tests/fixtures/lambda_capture_shadow.luna`
- `tests/fixtures/lambda_linear_parameter_invalid.luna`
- `tests/fixtures/lambda_nested_parameter_capture.luna`
- `tests/fixtures/lambda_nested_partial_capture.luna`
- `tests/fixtures/lambda_nested_transitive_capture.luna`
- `tests/fixtures/lambda_return_closure.luna`
- `tests/fixtures/legacy_fragment_invalid.luna`
- `tests/fixtures/logical_short_circuit.luna`
- `tests/fixtures/missing_return_invalid.luna`
- `tests/fixtures/named_record_construction.luna`
- `tests/fixtures/named_record_missing_field_invalid.luna`
- `tests/fixtures/named_record_unknown_field_invalid.luna`
- `tests/fixtures/never_return_value_invalid.luna`
- `tests/fixtures/never_type.luna`
- `tests/fixtures/nominal_modifier_invalid.luna`
- `tests/fixtures/optimization_constant_fold.luna`
- `tests/fixtures/ownership_affine_drop.luna`
- `tests/fixtures/ownership_affine_requires_move_invalid.luna`
- `tests/fixtures/ownership_all_return_paths_consume.luna`
- `tests/fixtures/ownership_disjoint_field_borrows.luna`
- `tests/fixtures/ownership_heap_parameter_borrow.luna`
- `tests/fixtures/ownership_if_all_paths_consume.luna`
- `tests/fixtures/ownership_if_partial_consume_invalid.luna`
- `tests/fixtures/ownership_loop_consumes_outer_invalid.luna`
- `tests/fixtures/ownership_loop_local_resource_valid.luna`
- `tests/fixtures/ownership_overlapping_field_borrows_invalid.luna`
- `tests/fixtures/ownership_partial_move_branch_invalid.luna`
- `tests/fixtures/ownership_partial_move_cleanup.luna`
- `tests/fixtures/ownership_partial_move_invalid.luna`
- `tests/fixtures/ownership_return_cleanup.luna`
- `tests/fixtures/ownership_return_path_leaks_invalid.luna`
- `tests/fixtures/ownership_return_path_valid.luna`
- `tests/fixtures/ownership_unreachable_after_return.luna`
- `tests/fixtures/post_let_usage_invalid.luna`
- `tests/fixtures/package_using_missing_alias_invalid.luna`
- `tests/fixtures/cffi_consumer.c`
- `tests/fixtures/packages/alias_collision/01_first.luna`
- `tests/fixtures/packages/alias_collision/02_second.luna`
- `tests/fixtures/packages/cffi_library/luna.package`
- `tests/fixtures/packages/cffi_library/src/api.luna`
- `tests/fixtures/packages/cffi_no_exports/luna.package`
- `tests/fixtures/packages/cffi_no_exports/src/api.luna`
- `tests/fixtures/packages/cffi_typed_export/luna.package`
- `tests/fixtures/packages/cffi_typed_export/src/api.luna`
- `tests/fixtures/packages/duplicate_export/01_shared.luna`
- `tests/fixtures/packages/duplicate_export/02_shared.luna`
- `tests/fixtures/packages/duplicate_export/03_main.luna`
- `tests/fixtures/packages/duplicate_version/01_greet.luna`
- `tests/fixtures/packages/duplicate_version/02_greet.luna`
- `tests/fixtures/packages/duplicate_version/03_main.luna`
- `tests/fixtures/packages/exported_package/01_math.luna`
- `tests/fixtures/packages/exported_package/02_main.luna`
- `tests/fixtures/packages/exported_package/luna.package`
- `tests/fixtures/packages/package_kind_application/luna.package`
- `tests/fixtures/packages/package_kind_application/src/main.luna`
- `tests/fixtures/packages/package_kind_invalid/luna.package`
- `tests/fixtures/packages/package_kind_invalid/src/main.luna`
- `tests/fixtures/packages/mismatched_package/01_first.luna`
- `tests/fixtures/packages/mismatched_package/02_second.luna`
- `tests/fixtures/packages/module_headers/01_math.luna`
- `tests/fixtures/packages/module_headers/02_main.luna`
- `tests/fixtures/packages/method_references/01_ops.luna`
- `tests/fixtures/packages/method_references/02_main.luna`
- `tests/fixtures/packages/multiple_parse_errors/01_first.luna`
- `tests/fixtures/packages/multiple_parse_errors/02_second.luna`
- `tests/fixtures/packages/self_using/01_main.luna`
- `tests/fixtures/panic.luna`
- `tests/fixtures/panic_message_type_invalid.luna`
- `tests/fixtures/parse_missing_binding_name.luna`
- `tests/fixtures/parse_multiple_declarations_invalid.luna`
- `tests/fixtures/rc_arc.luna`
- `tests/fixtures/rc_arc_core_app/luna.package`
- `tests/fixtures/rc_arc_core_app/src/main.luna`
- `tests/fixtures/rc_implicit_copy_invalid.luna`
- `tests/fixtures/recursive_structural_type_invalid.luna`
- `tests/fixtures/record_block_context.luna`
- `tests/fixtures/reflection_index_out_of_range.luna`
- `tests/fixtures/repl_session.txt`
- `tests/fixtures/resource_drop_after_use.luna`
- `tests/fixtures/resource_drop_copy_weaken_invalid.luna`
- `tests/fixtures/resource_drop_signature_invalid.luna`
- `tests/fixtures/resource_generic_drop.luna`
- `tests/fixtures/resource_generic_drop_layout_invalid.luna`
- `tests/fixtures/resource_recursive_named.luna`
- `tests/fixtures/resource_split_all_fields_move.luna`
- `tests/fixtures/resource_split_field_branch_early_return.luna`
- `tests/fixtures/resource_split_field_branch_merge.luna`
- `tests/fixtures/resource_split_field_branch_returns.luna`
- `tests/fixtures/resource_split_field_move.luna`
- `tests/fixtures/resource_split_field_scope_exit.luna`
- `tests/fixtures/resource_split_field_try.luna`
- `tests/fixtures/resource_split_owner_transfer.luna`
- `tests/fixtures/resource_split_scope_exit.luna`
- `tests/fixtures/result_ambiguous_constructor_invalid.luna`
- `tests/fixtures/result_basic.luna`
- `tests/fixtures/result_from_borrowed_source_invalid.luna`
- `tests/fixtures/result_from_conversion.luna`
- `tests/fixtures/result_from_resource.luna`
- `tests/fixtures/result_from_signature_invalid.luna`
- `tests/fixtures/result_match.luna`
- `tests/fixtures/result_match_non_exhaustive_invalid.luna`
- `tests/fixtures/result_match_resource.luna`
- `tests/fixtures/result_payload_abi_invalid.luna`
- `tests/fixtures/result_propagation.luna`
- `tests/fixtures/result_resource_cleanup.luna`
- `tests/fixtures/result_try_error_mismatch_invalid.luna`
- `tests/fixtures/result_try_fragment_invalid.luna`
- `tests/fixtures/result_try_non_result_function_invalid.luna`
- `tests/fixtures/result_try_non_result_invalid.luna`
- `tests/fixtures/result_unwrap_panic.luna`
- `tests/fixtures/safe_array_static_bounds_invalid.luna`
- `tests/fixtures/safe_array_wrong_element_invalid.luna`
- `tests/fixtures/safe_arrays.luna`
- `tests/fixtures/selector_inferred_signature_invalid.luna`
- `tests/fixtures/selector_metadata_ambiguous_invalid.luna`
- `tests/fixtures/selector_outside_view_invalid.luna`
- `tests/fixtures/selector_user_logic.luna`
- `tests/fixtures/static_slot_cost.luna`
- `tests/fixtures/slice_borrow.luna`
- `tests/fixtures/slice_bounds_invalid.luna`
- `tests/fixtures/slice_empty_tail.luna`
- `tests/fixtures/slice_write_source_invalid.luna`
- `tests/fixtures/slot_cardinality_contract_mismatch_invalid.luna`
- `tests/fixtures/slot_fragment_contract_mismatch_invalid.luna`
- `tests/fixtures/slot_fragment_removed_surface_invalid.luna`
- `tests/fixtures/slot_missing_contract_invalid.luna`
- `tests/fixtures/static_declaration_reflection.luna`
- `tests/fixtures/string_literal_local_cleanup.luna`
- `tests/fixtures/structural_enum_equivalence.luna`
- `tests/fixtures/structural_field_order_invalid.luna`
- `tests/fixtures/structural_generic_instance_reuse.luna`
- `tests/fixtures/structural_trait_coherence.luna`
- `tests/fixtures/structural_type_equivalence.luna`
- `tests/fixtures/symbol_query_all_ordered.luna`
- `tests/fixtures/symbol_query_all_empty.luna`
- `tests/fixtures/symbol_query_all_duplicate_key_invalid.luna`
- `tests/fixtures/symbol_query_all_missing_key_invalid.luna`
- `tests/fixtures/symbol_query_all_float_key_invalid.luna`
- `tests/fixtures/symbol_query_all_view_escape_invalid.luna`
- `tests/fixtures/symbol_query_all_ref_escape_invalid.luna`
- `tests/fixtures/symbol_query_all_view_return_escape_invalid.luna`
- `tests/fixtures/symbol_query_all_ref_return_escape_invalid.luna`
- `tests/fixtures/symbol_query_all_index_invalid.luna`
- `tests/fixtures/symbol_query_ambiguous_invalid.luna`
- `tests/fixtures/symbol_query_generic_invalid.luna`
- `tests/fixtures/symbol_query_no_match_invalid.luna`
- `tests/fixtures/symbol_query_non_function.luna`
- `tests/fixtures/symbol_query_non_function_call_invalid.luna`
- `tests/fixtures/symbol_query_non_function_generic_invalid.luna`
- `tests/fixtures/symbol_query_optional_ambiguous_invalid.luna`
- `tests/fixtures/symbol_query_optional_argument_escape_invalid.luna`
- `tests/fixtures/symbol_query_optional_escape_invalid.luna`
- `tests/fixtures/symbol_query_optional_none.luna`
- `tests/fixtures/symbol_query_optional_payload_argument_escape_invalid.luna`
- `tests/fixtures/symbol_query_optional_payload_return_escape_invalid.luna`
- `tests/fixtures/symbol_query_optional_payload_trait_argument_escape_invalid.luna`
- `tests/fixtures/symbol_query_optional_rebind_nested.luna`
- `tests/fixtures/symbol_query_optional_some.luna`
- `tests/fixtures/symbol_query_public.luna`
- `tests/fixtures/symbol_query_same_metadata_overload.luna`
- `tests/fixtures/symbol_query_signature_invalid.luna`
- `tests/fixtures/type_domains_reflection.luna`
- `tests/fixtures/type_domain_value_formation_invalid.luna`
- `tests/fixtures/type_relations.luna`
- `tests/fixtures/usage_block_linear_unconsumed_invalid.luna`
- `tests/fixtures/usage_block_loop_unconsumed_invalid.luna`
- `tests/fixtures/usage_block_pattern_unconsumed_invalid.luna`
- `tests/fixtures/usage_blocks.luna`
- `tests/fixtures/usage_contract_weaken_invalid.luna`
- `tests/fixtures/versioned_fragment_contract_change_invalid.luna`
- `tests/fixtures/workspaces/local/app/luna.package`
- `tests/fixtures/workspaces/local/app/src/main.luna`
- `tests/fixtures/workspaces/local/core/luna.package`
- `tests/fixtures/workspaces/local/core/src/alternate.luna`
- `tests/fixtures/workspaces/local/core/src/core.luna`
- `tests/fixtures/workspaces/local/luna.lock`
- `tests/fixtures/workspaces/local/luna.workspace`
- `tests/fragment_lowering_abi.cmake`
- `tests/cffi_artifact.cmake`
- `tests/native_artifact.cmake`
- `tests/native_artifact_consumer.py`
- `tests/native_artifact_mutate.py`
- `tests/native_artifact_oracle.py`
- `tests/native_artifact_test.cpp`
- `tests/moon_runtime_test.cpp`
- `tests/full_showcase.cmake`
- `tests/gpu_error_boundary_abi.cmake`
- `tests/gpu_target_split.cmake`
- `tests/install_smoke.cmake`
- `tests/iterator_materialized_aot.cmake`
- `tests/iterator_materialized_move_only_aot.cmake`
- `tests/iterator_move_only_aot.cmake`
- `tests/iterator_pipeline_aot.cmake`
- `tests/jit_aot_extended_parity.cmake`
- `tests/jit_aot_parity.cmake`
- `tests/jit_runtime_symbols.cmake`
- `tests/moon_cost_boundaries.cmake`
- `tests/moon_container_test.cpp`
- `tests/moon_container_model_test.cpp`
- `tests/moon_container_cli.cmake`
- `tests/moon_container_fuzz.cpp`
- `tests/moon_container_fuzz.dict`
- `tests/moon_container_fuzz_corpus.py`
- `tests/moon_container_oracle.py`
- `tests/moonir_canonical_closure_test.cpp`
- `tests/moonir_canonical_control_flow_test.cpp`
- `tests/moonir_canonical_cross_package_runtime_test.cpp`
- `tests/moonir_canonical_cross_package_container_test.cpp`
- `tests/moonir_canonical_runtime_slot_container_test.cpp`
- `tests/moonir_canonical_iterator_cleanup_test.cpp`
- `tests/moonir_canonical_iterator_ordering_test.cpp`
- `tests/moonir_canonical_iterator_recipes_test.cpp`
- `tests/moonir_canonical_iterator_terminals_test.cpp`
- `tests/moonir_canonical_iterator_test.cpp`
- `tests/moonir_canonical_pipeline_test.cpp`
- `tests/moonir_canonical_sealing_composition_test.cpp`
- `tests/moonir_canonical_sealing_functions_test.cpp`
- `tests/moonir_canonical_sealing_iterators_test.cpp`
- `tests/moonir_canonical_sealing_lowering_test.cpp`
- `tests/moonir_canonical_sealing_symbols_test.cpp`
- `tests/moonir_canonical_sealing_test.cpp`
- `tests/moonir_canonical_split_allocation_test.cpp`
- `tests/moonir_canonical_test.cpp`
- `tests/moonir_canonical_test_support.h`
- `tests/optimization_pipeline.cmake`
- `tests/package_export_abi.cmake`
- `tests/package_manifest_workspace.cmake`
- `tests/package_module_model.cmake`
- `tests/rc_arc_core.cmake`
- `tests/release_evidence_test.js`
- `tests/release_readiness.cmake`
- `tests/repl_smoke.cmake`
- `tests/repl_protocol_test.cpp`
- `tests/repl_worker_process_tree.cpp`
- `tests/resource_drop_aot.cmake`
- `tests/result_error_aot.cmake`
- `tests/result_extended_aot.cmake`
- `tests/return_cleanup_abi.cmake`
- `tests/rocm_isa_abi.cmake`
- `tests/rocm_smoke.cmake`
- `tests/runtime_abi_c_compile.c`
- `tests/runtime_abi_test.cpp`
- `tests/runtime_descriptor_test.cpp`
- `tests/runtime_fragment_concurrency_test.cpp`
- `tests/runtime_fragment_benchmark.cmake`
- `tests/runtime_fragment_affinity.cmake`
- `tests/compiled_fragment_benchmark.cmake`
- `tests/compiled_fragment_probe_protocol.cmake`
- `tests/compiled_fragment_pinned_protocol.cmake`
- `tests/compiled_fragment_pinned_protocol_test.cmake`
- `tests/compiled_fragment_pinned_series.cmake`
- `tests/compiled_fragment_pinned_bundle.cmake`
- `tests/compiled_fragment_pinned_bundle_test.cmake`
- `tests/compiled_fragment_pinned_fixture.cmake`
- `tests/compiled_fragment_series.cmake`
- `tests/compiled_fragment_series_protocol_test.cmake`
- `tests/compiled_fragment_bundle.cmake`
- `tests/compiled_fragment_bundle_test.cmake`
- `tests/compiled_fragment_probe_fixture.cmake`
- `tests/compiled_fragment_evidence_test.cmake`
- `tests/compiled_fragment_summary_test.cmake`
- `tests/runtime_fragment_test.cpp`
- `tests/runtime_gpu_error_test.cpp`
- `tests/semantic_regressions.cmake`
- `tests/source_manager_test.cpp`
- `tests/stable_core_parity.cmake`
- `tests/structured_cps_abi.cmake`
- `tools/benchmark_heterogeneous.sh`
- `tools/verify_locked_component_release.sh`
- `tools/verify_release_readiness.cmake`
- `tools/verify_release_evidence.js`
- `tools/compiled_fragment_evidence.cmake`
- `tools/package_compiled_fragment_evidence.cmake`
- `tools/compiled_fragment_pinned_evidence.cmake`
- `tools/package_compiled_fragment_pinned_evidence.cmake`
- `tools/summarize_compiled_fragment_bundle.py`
<!-- FILE_INVENTORY_END -->
