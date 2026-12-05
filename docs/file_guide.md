# Luna Repository File and Responsibility Guide

> Document category: implementation note / project policy
> Applies to: Luna 0.3.0 development
> Status: Internal
> Normative status: normative
> Implementation audit: pending this change (2026-07-31)

This is the authoritative index of physical repository directories and file responsibilities.
It answers where code and documentation belong without redefining language semantics. Language
contracts remain defined by the active reference documents and 0.3 overall design. The
0.2 Alpha semantic baseline is retained only as frozen migration evidence.

## 1. Usage rules

1. Every repository file must appear in the precise inventory at the end and inherits the
   nearest directory rule; a file-specific entry takes precedence.
2. Each file should have one primary responsibility. Orchestration spanning multiple stages
   belongs in a dedicated orchestrator rather than an existing implementation file.
3. Headers declare boundaries and stable data shapes; source files implement those boundaries.
   Header logic is allowed only when cross-translation-unit reuse is genuinely useful.
4. src must not depend on tests, examples, or benchmarks. core must not depend on driver,
   parser, sema, MoonIR, or codegen; backends must not call semantic analysis in reverse.
5. Test scripts assert behavior and fixtures provide inputs. Examples teach and are not the sole
   regression evidence.
6. Normative facts have one source of truth; READMEs, architecture diagrams, and topic guides
   summarize and link to it.
7. Adding, moving, or deleting a file requires updating this guide. luna.file-guide-inventory
   checks the precise inventory.
8. Human-facing Markdown uses English filenames and default content; Chinese uses a matching
   .zh-CN.md companion. Source, fixtures, lockfiles, licenses, and machine configuration are
   not duplicated as translations.

## 2. Dependency direction

~~~text
main -> driver
driver -> package/parser -> sema -> MoonIR -> codegen
                         \-> selector / instantiation
codegen -> runtime ABI

core / diagnostics are consumed by upper layers only
stdlib, examples, benchmarks, and tests consume the compiler
~~~

Cross-layer declarations are allowed for data models, but not reverse-stage execution. MoonIR
may retain type identity but must not query SemanticAnalyzer again; codegen may consume cleanup
obligations but must not rederive ownership.

## 3. Directory responsibilities

| Directory | Primary responsibility | Must not contain |
|---|---|---|
| .github/workflows/ | CI, Sanitizer, cross-platform build, release automation | Language semantics or CI-only semantic fixes |
| benchmarks/ | Reproducible performance workloads and runners | Correctness gates or unexplained performance claims |
| docs/ | User docs, implementation notes, roadmap, release boundaries | Duplicate authoritative language rules |
| docs/reference/ | Alpha contracts, semantic baseline, type and error models | Tutorials, roadmap, temporary status |
| examples/ | Independent readable language examples | Sole regression evidence or test assertions |
| examples/full_showcase/ | Complete workspace/package integration example | Compiler-internal test logic |
| src/ | Compiler and embedded Runtime implementation | Test data or tutorials |
| src/core/ | Backend-independent type, identity, layout, ownership, sysmeta models | AST, symbol tables, LLVM |
| src/diagnostics/ | Cross-stage diagnostic format | Stage-specific semantic decisions |
| src/driver/ | CLI, pipeline orchestration, REPL, JIT/AOT shell | Lexer, semantic, or codegen rules |
| src/lexer/ | Token definitions and lexing | AST or type checking |
| src/parser/ | AST data and parsing | Type inference or LLVM lowering |
| src/sema/ | Names, types, traits, ownership, borrow checking | MoonIR optimization or machine ABI |
| src/selector/ | Independent candidate-selection model | Parser or codegen orchestration |
| src/instantiation/ | Generic-instance requests, state, stable identity | AST semantic cloning or LLVM emission |
| src/moonir/ | Backend IR, lowering, verification, optimization, printing | Source name resolution or target details |
| src/codegen/ | Verified MoonIR to LLVM/JIT/AOT lowering | Re-running semantic or ownership inference |
| src/runtime/ | Runtime ABI, host services, GPU backend, plugin boundaries | Compile-time semantics |
| src/package/ | Package/module/workspace/lock loading | Unimplemented remote registry behavior |
| stdlib/ | Installed Luna core/standard-library workspace | Duplicated compiler hardcoding |
| tests/ | CTest drivers, ABI tests, assertions | User tutorials |
| tests/fixtures/ | Positive/negative/package/workspace inputs | CMake assertions or orchestration |
| tools/ | Developer helper commands | An implicit CI-only required step |

Unlisted future files under src subdirectories inherit their directory rule. A fixture ending
in _invalid is expected to be rejected; other Luna fixtures are positive, runtime-failure, or
script-defined special inputs.

## 4. Root files and automation

- .gitattributes keeps shell scripts on LF across all development platforms; .gitignore excludes
  build trees and generated artifacts without hiding versioned sources or baselines.
- CMakeLists.txt owns targets, installation layout, and CTest registration; assertions remain in
  tests scripts.
- VERSION is the sole complete release-version source.
- CHANGELOG.md records user-visible changes and migration; it does not replace references.
- CONTRIBUTING.md defines contribution and commit-subject conventions.
- README.md is the English project entry; README.zh-CN.md is its Chinese counterpart.
- CI workflows own platform gates; release.yml owns tag checks, prebuilt packages, checksums,
  and prerelease publication. release-evidence.yml independently checks locked public release
  metadata and asset digests.

## 5. Source responsibility boundaries

- Driver files own command dispatch, pipeline orchestration, REPL, and AOT linking.
  `MoonGeneration` and `NativeGeneration` are the internal verified-artifact
  adapters, including typed load-once publication; they feed the EV004 control
  plane but are not a second activation API. `MoonRuntime` owns pinned/switchable typed
  requirements, retained leases, first publication, activation, and rollback.
  Moon's explicit LLVM IR profile sets a loader-owned materialization key;
  Runtime compares that key independently of artifact content during load-once.
- Package files own manifests, locks, source graphs, and package merging.
- Core files own ownership, sysmeta, type identity, type relations, and layout.
- Lexer/parser files own tokens, AST, parsing, and syntax recovery.
- Sema files own names, types, generics, constexpr, traits, ownership, borrowing, and typed AST.
- Tooling files own versioned in-memory source documents, editor position
  conversion, and retained read-only frontend analysis snapshots.
- Selector and instantiation files own candidate selection and generic-instance state.
- MoonIR files own lowering, verification, optimization, and deterministic printing.
  `MoonIRModule.h` also holds immutable compiler-issued Slot publication evidence;
  `ContainerModel.cpp` derives it from verified owner artifacts and checks explicit
  dependency evidence without changing the serialized import/export tables.
- Codegen files are split by module, function, statement, expression, cleanup, execution,
  fragments, GPU, iterators, range analysis, descriptors, and helper concerns.
  `NativeRefUnitFacts.h/.cpp` derives borrowed Ref/unit source identities from
  sealed MoonIR and emits a v4 descriptor after generated-entry proof. Ordinary
  Native builds validate a disposable linked preview; the internal test output
  path also exercises a sealed artifact at its package destination. The default
  source publication gate remains closed.
- Runtime files own versioned C ABIs and host/GPU/plugin services.
  The opt-in native `runtime_fragment_benchmark.cpp` supports separate uncontrolled
  and measurement-thread-pinned records. `runtime_fragment_benchmark.cmake`
  validates either explicit mode; `runtime_fragment_affinity.cmake` checks allowed
  CPU lookup, pinned correctness and unsupported/disallowed rejection in platform
  CI, without changing the default build/CTest or production Runtime APIs.
  `fragment_thread_affinity.h` is the probe-only shared controller; pinned native
  v2 and compiled pinned v1 records separately bind its source digest. Compiled
  setup remains unpinned. `compiled_fragment_pinned_protocol.cmake` validates only
  pinned raw records; its synthetic default test checks mode separation without
  starting probes. Existing observation bundles remain uncontrolled-only.
  `compiled_fragment_pinned_series.cmake` separately samples fresh pinned
  processes and publishes a closed directory with source/CPU identities.
  `compiled_fragment_pinned_bundle.cmake` selects the pinned mode of the shared
  private reader core; the default entry point stays uncontrolled-only. Its
  synthetic test shares `compiled_fragment_pinned_fixture.cmake` with the raw
  protocol test and never starts a timing probe. CI retains the pinned directory
  in a separate portable pinned evidence package alongside old evidence, never as
  a default-summary input.
  The compiler-linked `compiled_fragment_benchmark.cpp/.h` lives under benchmarks;
  `moonir-canonical-test` routes its explicit timing mode and default non-timed
  O0/O2/O3 workload and cache/configuration checks. Its CMake script validates
  v2 profile/provenance and 81 samples per profile, not latency.
  `compiled_fragment_probe_protocol.cmake` is pure shared record/schedule validation;
  `compiled_fragment_series.cmake` runs opt-in fresh processes and publishes a
  hash-bound bundle only after validation. Its synthetic protocol test never
  invokes timing mode.
  `compiled_fragment_bundle.cmake` accepts an unpacked bundle read-only, checking
  source identities, byte hashes and exact raw-to-combined mappings. Its default
  synthetic file-fixture test shares `compiled_fragment_probe_fixture.cmake`
  with the in-memory protocol test; neither invokes a timing binary.
  `tools/package_compiled_fragment_evidence.cmake` copies an accepted bundle and
  its exact-byte validation inputs to a fresh portable directory, publishing an
  index last. `tools/compiled_fragment_evidence.cmake` checks only its closed file
  inventory and byte hashes, never executing the archived scripts. The synthetic
  evidence test covers relocation and the separate trust/approval boundaries.
  `tools/package_compiled_fragment_pinned_evidence.cmake` and
  `tools/compiled_fragment_pinned_evidence.cmake` explicitly select separate pinned
  export/byte-check protocols in the shared private core. The 17-source snapshot
  includes the controller and pinned reader/validator; old evidence keeps its
  12-source inventory. Both synthetic gates share the evidence test script.
  `tools/summarize_compiled_fragment_bundle.py` uses the trusted checkout reader
  before emitting read-only descriptive process/profile statistics. Default
  uncontrolled and explicit `--mode pinned` use separate readers/report protocols,
  share aggregation and preserve their measurement scope; neither auto-detects a mode.
  Its two synthetic CTest gates share one script, reuse the suite's Python 3.8+
  dependency and never invoke a timing probe.
  `RuntimeDescriptorABI.h` is the installed in-memory descriptor contract;
  `RuntimeDescriptor.h/.cpp` validate one lease-owned registry and provide
  exact typed lookup without defining source-language query syntax.
  `RuntimeFragmentABI.h` freezes the factory/environment/execution-thunk ABI;
  `RuntimeFragment.h/.cpp` construct move-only, generation-pinned references
  after one-time nominal and environment validation, and expose immutable
  exact-Slot candidate snapshots without embedding host selection policy.
  `RuntimeFragmentCompilerBridge.h` declares the unpublished compiler-only
  borrowed-Ref context derivation and owning-cell cleanup bridge.
  `RuntimeOwnedResult.h` declares the internal unique-cell owner carrier and
  adoption/Drop statuses; the Runtime implementation retains its generated
  Drop entry and code lease until cleanup completes. Its C adoption bridge
  accepts only a host-supplied live lease context, not a Native export ABI.

SemanticAnalyzer is the stable tooling/compiler facade and exposes the read-only Symbol Catalog.
SemanticContext is the single internal
owner of semantic state, cross-component orchestration, and shared services. BodyAnalyzer,
DeclarationCollector, ControlAnalyzer,
TypeResolver, and CompileTimeEvaluator are the extracted components;
SemanticContextAccess provides a distinct capability for each component, and
SemanticAnalysisSupport holds their shared pure helpers. New semantic subsystems depend on
context/core through a scoped capability and must not create duplicate catalogs; splitting only
to reduce line count remains insufficient.

## 6. Documentation, examples, and tests

English is the default documentation entry point. Every human-facing document should have a
matching Chinese companion, with the exception of source code, fixtures, lockfiles, licenses,
and machine configuration. The former getting_started.en.md is retained only as a short
migration entry; the canonical English file is getting_started.md and the Chinese file is
getting_started.zh-CN.md.

The documentation migration is complete for the current reference, architecture, roadmap,
testing, runtime ABI, package, iterator, standard-library, compile-time, fragment,
heterogeneous-compute, and versioning documents. Only the transitional getting-started entry
remains outside the canonical pair.

The paired Luna 0.3 overall design draft is the umbrella RFC for the clean-break language,
artifact, trust-boundary, resource, single-layer MoonIR, and evolution direction. The paired
Luna 0.3 evolution audit remains a subordinate historical model-convergence and slot/fragment
assessment. Both are design records, not part of the 0.2 normative reference or a claim of
implementation. The paired 0.2-to-0.3 migration record owns the breaking-change register and
the independently replayable final 0.2 corpus; it does not add a compatibility path.

Examples demonstrate one topic per file; full_showcase is the combined Alpha example.
Benchmark runners are responsible for reproducible
build, sampling, and reporting. `cpp23_allocation_support.cpp` keeps the C++ allocation
workload observable across a non-LTO translation-unit boundary.

Test scripts own assertions for exit status, diagnostics, IR, ABI, and output. Fixtures own
source inputs. semantic_regressions.cmake is the positive/negative language matrix; other
scripts cover AOT/JIT, MoonIR, packages, Runtime, GPU, fragments, iterators, install, and
release boundaries.
`runtime_fragment_concurrency_test.cpp` owns the handshake-driven native Fragment
publication/dispatch and post-Runtime pinned-context lifetime gate. Its standalone
target compiles the Runtime sources directly for ASan/UBSan and TSan coverage.

## 7. Exact file inventory

This inventory is checked by luna.file-guide-inventory. Each entry inherits the nearest rule
above; the inventory proves coverage and does not repeat semantic explanations. Build trees,
Git internals, and ignored generated artifacts are excluded.

<!-- FILE_INVENTORY_BEGIN --><!-- FILE_INVENTORY_BEGIN -->
- `.github/workflows/commit-subjects.yml`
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
- `CONTRIBUTING.md`
- `LICENSE-APACHE`
- `LICENSE-MIT`
- `README.md`
- `README.zh-CN.md`
- `VERSION`
- `ecosystem.lock.json`
- `benchmarks/cpp23_allocation_support.cpp`
- `benchmarks/cpp23_cpu_suite.cpp`
- `benchmarks/cpp23_cpu_suite_extended.cpp`
- `benchmarks/cpp23_hip_vector.cpp`
- `benchmarks/luna_cpu_allocation.luna`
- `benchmarks/luna_cpu_arithmetic.luna`
- `benchmarks/luna_cpu_array.luna`
- `benchmarks/luna_cpu_array_scan.luna`
- `benchmarks/luna_cpu_bitmix.luna`
- `benchmarks/luna_cpu_branch.luna`
- `benchmarks/luna_cpu_calls.luna`
- `benchmarks/luna_cpu_chase.luna`
- `benchmarks/luna_cpu_divmod.luna`
- `benchmarks/luna_cpu_find.luna`
- `benchmarks/luna_cpu_hash.luna`
- `benchmarks/luna_cpu_nested.luna`
- `benchmarks/luna_cpu_recursion.luna`
- `benchmarks/luna_cpu_reduction.luna`
- `benchmarks/luna_cpu_rotate.luna`
- `benchmarks/luna_cpu_saxpy.luna`
- `benchmarks/luna_cpu_sort.luna`
- `benchmarks/luna_cpu_stream_copy.luna`
- `benchmarks/luna_cpu_stream_read.luna`
- `benchmarks/luna_cpu_stream_write.luna`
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
- `benchmarks/run_cpu_suite_extended.sh`
- `benchmarks/run_heterogeneous_scale.sh`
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
- `docs/ecosystem_release.md`
- `docs/ecosystem_release.zh-CN.md`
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
- `docs/core_freeze.md`
- `docs/core_freeze.zh-CN.md`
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
- `docs/starter/README.md`
- `docs/starter/README.zh-CN.md`
- `docs/starter/codegen.md`
- `docs/starter/codegen.zh-CN.md`
- `docs/starter/core_tooling_rest.md`
- `docs/starter/core_tooling_rest.zh-CN.md`
- `docs/starter/debugging.md`
- `docs/starter/debugging.zh-CN.md`
- `docs/starter/frontend_driver_runtime.md`
- `docs/starter/frontend_driver_runtime.zh-CN.md`
- `docs/starter/glossary.md`
- `docs/starter/glossary.zh-CN.md`
- `docs/starter/moonir.md`
- `docs/starter/moonir.zh-CN.md`
- `docs/starter/pipeline.md`
- `docs/starter/pipeline.zh-CN.md`
- `docs/starter/prerequisites_abi.md`
- `docs/starter/prerequisites_abi.zh-CN.md`
- `docs/starter/prerequisites_llvm.md`
- `docs/starter/prerequisites_llvm.zh-CN.md`
- `docs/starter/sema.md`
- `docs/starter/sema.zh-CN.md`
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
- `src/core/CoreContracts.h`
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
- `src/driver/NativeTypedDescriptor.h`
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
- `src/runtime/RuntimeFragmentCompilerBridge.h`
- `src/runtime/RuntimeOwnedResult.h`
- `src/runtime/ApplicationHostServices.cpp`
- `src/runtime/ApplicationHostServices.h`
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
- `stdlib/sys/luna.package`
- `stdlib/sys/src/alloc.luna`
- `stdlib/sys/src/console.luna`
- `stdlib/sys/src/fs.luna`
- `stdlib/sys/src/prelude.luna`
- `stdlib/alloc/luna.package`
- `stdlib/alloc/src/prelude.luna`
- `stdlib/luna.lock`
- `stdlib/luna.workspace`
- `stdlib/std/luna.package`
- `stdlib/std/src/io.luna`
- `tests/aot_runtime_boundary.cmake`
- `tests/analysis_protocol.cmake`
- `tests/analysis_snapshot_test.cpp`
- `tests/aot_package_fixture.cmake`
- `tests/benchmark_package_smoke.cmake`
- `tests/builtin_types_test.cpp`
- `tests/compiler_identity.cmake`
- `tests/control_flow_aot.cmake`
- `tests/core_contracts_test.cpp`
- `tests/effect_requirements_test.cpp`
- `tests/effenv_one_shot.cmake`
- `tests/fixtures/effenv_forwarding.luna`
- `tests/fixtures/effenv_one_shot.luna`
- `tests/core_option.cmake`
- `tests/core_result.cmake`
- `tests/symbol_catalog_test.cpp`
- `tests/core_surface.cmake`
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
- `tests/fixtures/contextual_integer_inference.luna`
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
- `tests/fixtures/runtime_fragment_container/refprep/luna.package`
- `tests/fixtures/runtime_fragment_container/refprep/src/effects.luna`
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
- `tests/fixtures/float_literal_overflow_invalid.luna`
- `tests/fixtures/fragment_contracts.luna`
- `tests/fixtures/fragment_nested_continuation.luna`
- `tests/fixtures/fragment_nested_discard.luna`
- `tests/fixtures/exported_fragment_dynamic_body_invalid.luna`
- `tests/fixtures/exported_fragment_dynamic_call_invalid.luna`
- `tests/fixtures/exported_runtime_slot_entry_invalid.luna`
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
- `tests/fixtures/iterator_slice_into_invalid.luna`
- `tests/fixtures/iterator_slice_mut_invalid.luna`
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
- `tests/fixtures/native_v1_artifact_fixture.c`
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
- `tests/fixtures/packages/member_references/01_models.luna`
- `tests/fixtures/packages/member_references/02_main.luna`
- `tests/fixtures/packages/multiple_parse_errors/01_first.luna`
- `tests/fixtures/packages/multiple_parse_errors/02_second.luna`
- `tests/fixtures/packages/self_using/01_main.luna`
- `tests/fixtures/panic.luna`
- `tests/fixtures/panic_message_type_invalid.luna`
- `tests/fixtures/print_unsupported_type_invalid.luna`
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
- `tests/fixtures/unsigned_integer_codegen.luna`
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
- `tests/fixtures/workspaces/std_io/app/luna.package`
- `tests/fixtures/workspaces/std_io/app/src/main.luna`
- `tests/fixtures/workspaces/std_io/luna.lock`
- `tests/fixtures/workspaces/std_io/luna.workspace`
- `tests/fixtures/workspaces/std_io/stdin.txt`
- `tests/fragment_lowering_abi.cmake`
- `tests/cffi_artifact.cmake`
- `tests/native_artifact.cmake`
- `tests/native_abi_layout_probe.c`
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
- `tests/moonir_canonical_sealing_composition_test.cpp`
- `tests/moonir_canonical_sealing_functions_test.cpp`
- `tests/moonir_canonical_sealing_iterators_test.cpp`
- `tests/moonir_canonical_sealing_lowering_test.cpp`
- `tests/moonir_canonical_sealing_symbols_test.cpp`
- `tests/moonir_canonical_split_allocation_test.cpp`
- `tests/moonir_canonical_test.cpp`
- `tests/moonir_canonical_pipeline_test.cpp`
- `tests/moonir_canonical_sealing_test.cpp`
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
- `tests/runtime_allocation_abi_test.cpp`
- `tests/runtime_application_host_test.cpp`
- `tests/runtime_default_allocation_test.cpp`
- `tests/runtime_filesystem_abi_test.cpp`
- `tests/runtime_gpu_error_test.cpp`
- `tests/semantic_regressions.cmake`
- `tests/source_manager_test.cpp`
- `tests/stable_core_parity.cmake`
- `tests/std_io_smoke.cmake`
- `tests/structured_cps_abi.cmake`
- `tools/benchmark_analyze.sh`
- `tools/benchmark_heterogeneous.sh`
- `tools/benchmark_probe.py`
- `tools/check_commit_subjects.py`
- `tools/gen_cpu_bench_sources.py`
- `tools/gen_heterogeneous_scale.py`
- `tools/verify_ecosystem_lock.cmake`
- `tools/verify_locked_component_release.sh`
- `tools/verify_release_readiness.cmake`
- `tools/verify_release_evidence.js`
- `tools/compiled_fragment_evidence.cmake`
- `tools/package_compiled_fragment_evidence.cmake`
- `tools/compiled_fragment_pinned_evidence.cmake`
- `tools/package_compiled_fragment_pinned_evidence.cmake`
- `tools/summarize_compiled_fragment_bundle.py`
- `Doxyfile`
- `docs/starter/files/codegen.md`
- `docs/starter/files/codegen.zh-CN.md`
- `docs/starter/files/codegen/CGHelpers.md`
- `docs/starter/files/codegen/CGHelpers.zh-CN.md`
- `docs/starter/files/codegen/CodeGenerator.md`
- `docs/starter/files/codegen/CodeGenerator.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorCleanup.md`
- `docs/starter/files/codegen/CodeGeneratorCleanup.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorControlFlow.md`
- `docs/starter/files/codegen/CodeGeneratorControlFlow.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorExecution.md`
- `docs/starter/files/codegen/CodeGeneratorExecution.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorExpressions.md`
- `docs/starter/files/codegen/CodeGeneratorExpressions.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorFunctions.md`
- `docs/starter/files/codegen/CodeGeneratorFunctions.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorGpu.md`
- `docs/starter/files/codegen/CodeGeneratorGpu.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorIterator.md`
- `docs/starter/files/codegen/CodeGeneratorIterator.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorModule.md`
- `docs/starter/files/codegen/CodeGeneratorModule.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorRangeAnalysis.md`
- `docs/starter/files/codegen/CodeGeneratorRangeAnalysis.zh-CN.md`
- `docs/starter/files/codegen/CodeGeneratorRuntimeDescriptors.md`
- `docs/starter/files/codegen/CodeGeneratorRuntimeDescriptors.zh-CN.md`
- `docs/starter/files/core.md`
- `docs/starter/files/core.zh-CN.md`
- `docs/starter/files/diagnostics.md`
- `docs/starter/files/diagnostics.zh-CN.md`
- `docs/starter/files/driver.md`
- `docs/starter/files/driver.zh-CN.md`
- `docs/starter/files/instantiation.md`
- `docs/starter/files/instantiation.zh-CN.md`
- `docs/starter/files/lexer.md`
- `docs/starter/files/lexer.zh-CN.md`
- `docs/starter/files/macro.md`
- `docs/starter/files/macro.zh-CN.md`
- `docs/starter/files/main.md`
- `docs/starter/files/main.zh-CN.md`
- `docs/starter/files/moonir.md`
- `docs/starter/files/moonir.zh-CN.md`
- `docs/starter/files/moonir/Container.md`
- `docs/starter/files/moonir/Container.zh-CN.md`
- `docs/starter/files/moonir/ContainerModel.md`
- `docs/starter/files/moonir/ContainerModel.zh-CN.md`
- `docs/starter/files/moonir/ControlFlowBuilder.md`
- `docs/starter/files/moonir/ControlFlowBuilder.zh-CN.md`
- `docs/starter/files/moonir/Lowering.md`
- `docs/starter/files/moonir/Lowering.zh-CN.md`
- `docs/starter/files/moonir/MoonIR.md`
- `docs/starter/files/moonir/MoonIR.zh-CN.md`
- `docs/starter/files/moonir/Optimizer.md`
- `docs/starter/files/moonir/Optimizer.zh-CN.md`
- `docs/starter/files/moonir/Printer.md`
- `docs/starter/files/moonir/Printer.zh-CN.md`
- `docs/starter/files/moonir/Sealer.md`
- `docs/starter/files/moonir/Sealer.zh-CN.md`
- `docs/starter/files/moonir/Verifier.md`
- `docs/starter/files/moonir/Verifier.zh-CN.md`
- `docs/starter/files/package.md`
- `docs/starter/files/package.zh-CN.md`
- `docs/starter/files/parser.md`
- `docs/starter/files/parser.zh-CN.md`
- `docs/starter/files/runtime.md`
- `docs/starter/files/runtime.zh-CN.md`
- `docs/starter/files/runtime/ApplicationHostServices.md`
- `docs/starter/files/runtime/ApplicationHostServices.zh-CN.md`
- `docs/starter/files/runtime/Runtime.md`
- `docs/starter/files/runtime/Runtime.zh-CN.md`
- `docs/starter/files/runtime/RuntimeABI.md`
- `docs/starter/files/runtime/RuntimeABI.zh-CN.md`
- `docs/starter/files/selector.md`
- `docs/starter/files/selector.zh-CN.md`
- `docs/starter/files/sema.md`
- `docs/starter/files/sema.zh-CN.md`
- `docs/starter/files/sema/BodyAnalyzer.md`
- `docs/starter/files/sema/BodyAnalyzer.zh-CN.md`
- `docs/starter/files/sema/CompileTimeEvaluator.md`
- `docs/starter/files/sema/CompileTimeEvaluator.zh-CN.md`
- `docs/starter/files/sema/ControlAnalyzer.md`
- `docs/starter/files/sema/ControlAnalyzer.zh-CN.md`
- `docs/starter/files/sema/DeclarationCollector.md`
- `docs/starter/files/sema/DeclarationCollector.zh-CN.md`
- `docs/starter/files/sema/Inference.md`
- `docs/starter/files/sema/Inference.zh-CN.md`
- `docs/starter/files/sema/OwnershipChecker.md`
- `docs/starter/files/sema/OwnershipChecker.zh-CN.md`
- `docs/starter/files/sema/SemanticAnalysisSupport.md`
- `docs/starter/files/sema/SemanticAnalysisSupport.zh-CN.md`
- `docs/starter/files/sema/SemanticAnalyzer.md`
- `docs/starter/files/sema/SemanticAnalyzer.zh-CN.md`
- `docs/starter/files/sema/SemanticContext.md`
- `docs/starter/files/sema/SemanticContext.zh-CN.md`
- `docs/starter/files/sema/SemanticContextAccess.md`
- `docs/starter/files/sema/SemanticContextAccess.zh-CN.md`
- `docs/starter/files/sema/SymbolTable.md`
- `docs/starter/files/sema/SymbolTable.zh-CN.md`
- `docs/starter/files/sema/TraitChecker.md`
- `docs/starter/files/sema/TraitChecker.zh-CN.md`
- `docs/starter/files/sema/TypeResolver.md`
- `docs/starter/files/sema/TypeResolver.zh-CN.md`
- `docs/starter/files/sema/TypeSystem.md`
- `docs/starter/files/sema/TypeSystem.zh-CN.md`
- `docs/starter/files/tooling.md`
- `docs/starter/files/tooling.zh-CN.md`
- `docs/starter/files/version.md`
- `docs/starter/files/version.zh-CN.md`
<!-- FILE_INVENTORY_END -->
