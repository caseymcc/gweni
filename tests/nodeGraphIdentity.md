# NodeGraph scenario identity verification

Task #1044 corrects the example harness's classification of nodes added through
the Add menu. This record keeps the unmodified baseline separate from the
regression and final verification.

## Unmodified current-main baseline

Recorded on 2026-12-12, before changing any classifier or snapshot:

- Clean `HEAD` and `origin/main`:
  `95a34c8eeb8e80574623c2c99d0941a100d5ec7b`.
  `git status --porcelain=v1` was empty before and after verification;
  `git diff --exit-code origin/main` exited 0.
- Build container: `VCPKG_ROOT=/opt/vcpkg`, GCC 11.4.0, CMake 4.5.1,
  binary/download caches under `/vcpkg-cache`.
- `./generate.sh linux` exited 0.
- `cmake --build build_linux_x64_debug -j 8` exited 0.
  Configuration and building took no lock, as required by the project.
- Debug configuration, `-g` without `NDEBUG`, tests and Vulkan enabled,
  `x64-linux`, vcpkg toolchain with `cmake/linux_toolchain.cmake`.

From `/work/gweni`:

```sh
mm run --lock render -- ctest --test-dir build_linux_x64_debug \
  -R '^(controltest_verify_layout_node_graph|controltest_node_graph(_vulkan)?)$' \
  --output-on-failure
```

CTest exited 0 and executed all three cases:

| Check | Result |
| --- | --- |
| `controltest_verify_layout_node_graph` | Passed |
| `controltest_node_graph` | Passed |
| `controltest_node_graph_vulkan` | Passed |

There were no failures. The Vulkan registration sets
`GWENI_VULKAN_VALIDATION=1`, the configured validation-layer path, and lavapipe
through both driver environment variables. `mm` reported that `render` was
not managed on this host and continued without it; the required lock command
was used.

The passing baseline does not refute the allocator-dependent defect. Prior
clean-main reproduction at `3c1bb1087b30c9a3c9c875a1fe3c62a102e5f4a5`
is preserved in `r5984-task-proof-nodegraph-baseline.log`. The associated
diagnostic and GDB references show Texture Coordinate ID 12 replaced by
Value ID 506 at address `0x577e583d0f90`, with the expected `(230,430)`
position, while the pointer classifier returned null. The retrieved
`r5986-task-revision-ctest-context-parallel.log` reports 333/335 passing,
with only the two GL NodeGraph checks failing.

All three r5984 references and the r5986 reference were retrieved and read.
Retrieval of the three requested r5951 references failed twice at the store;
master-mind issue #1045 records the transfer errors. Those #1038 results
were not a clean-main baseline.

Raw evidence is retained under `$MM_TASK_DIR/step1/`, and registered for
retrieval with:

```sh
mm ref get r5992-nodegraph-current-main-baseline
```

It includes `baseline-metadata.log`, `configure.log`, `build.log`, status
files, `focused-baseline.log`, `focused-LastTest.log`,
`focused-registration.json`, the compiler flags and CMake cache.

## Implementation seam identified for the regression

The Add-menu block in `examples/openglcore/controltest.cpp` contains one
`newNode` lambda and three historical snapshots. A small internal header
beside the harness can share capture and classification with a focused
headless unit test. Capture scalar control IDs while nodes are live, then
compare each current live node's ID against snapshot membership.

The deterministic fixture can expose a real Node's protected constructor
in a test-only subclass, initialize it through `recursiveInit`, and explicitly
destroy and placement-construct it in aligned owned storage. A separate
survivor precedes the replacement in the current-node list. The regression
must cover unchanged nodes, a survivor-only list after removal, and the
same-address replacement with a different real control ID.

This leaves Base's never-reused IDs, delayed menu-target resolution, dying-node
link protection, and every scenario assertion and locality budget intact.
The test belongs in a new `tests/unit/*.cpp` with an opening coverage comment;
the existing glob and doctest discovery need no registration change.

## Shared classifier and deterministic regression

`examples/openglcore/nodeGraphIdentity.h` now captures scalar control IDs
while nodes are live and finds a current node whose ID is absent from that
snapshot. `runNodeGraphScenario` uses these same functions for Add Math,
Add Value after Delete and intervening frames, and Add Mix in Delete's input
batch. All title, position, link, menu, locality, layout, settled-frame and
teardown assertions and budgets are unchanged. No production code or public
API changed; the header needs no GL, app or capture library.

`tests/unit/nodeGraphIdentity.cpp` contains one case:
`NodeGraph scenario identifies a new node at a reused address`.
It initializes real Nodes with the headless skin, explicitly destroys one,
then placement-constructs its replacement in the same aligned owned storage.
RAII ends the placement lifetime without freeing that storage. It checks
same address/different ID, replacement classification with a survivor first
in the live list, unchanged-node and survivor-only null results, and a null
result after capturing the replacement. It also verifies the original ID
stays unresolvable while the replacement's ID resolves to the replacement.

### Falsification

Saved the exact ID-based header as
`$MM_TASK_DIR/step2/nodeGraphIdentity.h.pre-mutation`. Temporarily changed
both keys in `examples/openglcore/nodeGraphIdentity.h:24,32`:

```cpp
node->getControlId()  // before and restored
reinterpret_cast<size_t>(node)  // temporary old address identity
```

This changes only snapshot capture and membership classification.
`cmake --build build_linux_x64_debug --target gweni_unit_tests -j 8`
exited 0 with the mutation active. Both commands below then exited 1,
executing the intended case without a render lock:

```sh
build_linux_x64_debug/tests/gweni_unit_tests \
  --test-case='NodeGraph scenario identifies a new node at a reused address'
build_linux_x64_debug/tests/gweni_unit_tests \
  --source-file='*nodeGraphIdentity.cpp'
```

Both reached `tests/unit/nodeGraphIdentity.cpp:67`,
`CHECK(found == replacement)`: actual `found` was null, expected a nonnull
replacement (doctest rendered the pointer comparison as `nullptr == 1`).
The logged values were:

| Run | Original address | Replacement address | Original ID | Replacement ID | Survivor ID |
| --- | --- | --- | --- | --- | --- |
| Single case | 140735877885808 | 140735877885808 | 8 | 16 | 0 |
| Containing file | 140734224586672 | 140734224586672 | 8 | 16 | 0 |

Each run executed 1 case and 9 assertions: 8 passed and only the replacement
assertion failed. Other failing cases in the containing-file run: **none**;
this focused file contains one case. Thus no-new and survivor-only checks
also passed under the old rule.

Restored the saved header bytes exactly, with equality checked before
rebuilding. Saved and restored SHA-256:
`d9b43c48a0a2c12a97ae335497854dc79e5575e13606c72c2b85980e9ce1928d`.
Both selectors had passed before mutation after fixing the fixture's skin
initialization order; the initial setup assertion is retained in logs and
is not counted as falsification.

Raw commands, outputs and statuses are in `$MM_TASK_DIR/step2/`:
`configure.*`, `build.*`, `fixture-build.*`, `initial-{single,file}.log`,
`fixed-fixture-{single,file}.log`, `mutated-build.*`,
`mutated-{single,file}.log`, `mutation.log` and `restoration.log`.

### Restored checks for step 2

`./generate.sh linux` and the restored full
`cmake --build build_linux_x64_debug -j 8` both exited 0, without locks.
Debug assertions remain enabled (`-g`, no `NDEBUG`); Vulkan and tests remain
ON. After exact restoration and rebuilding, both commands above exited 0:
each executed 1 case and all 9 assertions passed. CTest discovery confirmed
exactly one matching `unit:` registration, with no `gpu` label. Evidence:
`restored-build.*`, `restored-{single,file}.log` and
`regression-registration.json` under `$MM_TASK_DIR/step2/`.

This harness-only change has no visible UI or sample-image change.

## Final verification

Recorded on 2026-12-12 against implementation commit
`db8674e2` on `mm/1044-fix-nodegraph-controltest-identity-check`.
The working tree was clean before verification. Inside the build container
(`VCPKG_ROOT=/opt/vcpkg`), `./generate.sh linux` and
`cmake --build build_linux_x64_debug -j 8` both exited 0 without locks.
The unit and ControlTest compiler flags still contain `-g` without `NDEBUG`;
Vulkan remains ON. The Vulkan scenario registration enables validation
and pins lavapipe. The new unit registration has no `gpu` label.

The restored single-case and containing-file commands in the falsification
section each exited 0 again, executing exactly 1 case and 9/9 assertions.
The classifier header also matches the exact saved pre-mutation bytes and
SHA-256 recorded above.

These commands then ran in order, with the full context and headless suites
in separate runs:

```sh
mm run --lock render -- ctest --test-dir build_linux_x64_debug \
  -R '^(controltest_verify_layout_node_graph|controltest_node_graph(_vulkan)?)$' \
  --output-on-failure
mm run --lock render -- ctest --test-dir build_linux_x64_debug \
  -L gpu --output-on-failure
ctest --test-dir build_linux_x64_debug -LE gpu --output-on-failure
```

| Run | Exit | Executed/passed | Real time |
| --- | --- | --- | --- |
| Focused context | 0 | 3/3 | 4.92 s |
| Full context | 0 | 335/335 | 2001.45 s |
| Full headless, without a lock | 0 | 3000/3000 | 131.26 s |

No failures, exclusions added, skipped checks, or weakened assertions.
The context suite includes 126 Vulkan-labelled tests, both NodeGraph
scenarios and its layout check, teardown and settled/locality checks,
backend counters and pixel comparisons at scales 1 and 2, and `docs_samples`.
The latter passed byte for byte; no samples were regenerated.
All 2,986 unit cases passed, including the new regression as CTest test
`unit:NodeGraph scenario identifies a new node at a reused address`.
As in the baseline, `mm` reported that `render` was unmanaged on this host
and continued; both context commands requested the prescribed lock.

Final logs, exact command arrays, exit-status files, compiler flags,
registration/environment, restoration recheck and CTest `LastTest.log`
copies are under `$MM_TASK_DIR/step3/`, especially
`restored-{single,file}.log`, `focused-context.log`, `full-context.log`
and `full-headless.log`. Portable evidence:

```sh
mm ref get r5994-nodegraph-final-verification
```

The review contains only the internal example helper, its three scenario
call sites, the deterministic headless regression, and this evidence record.
No production source, public API, update/render work, or UI behaviour changed.
The earlier evidence-store retrieval issue remains tracked separately as
master-mind #1045; it did not prevent baseline, falsification or final checks.
