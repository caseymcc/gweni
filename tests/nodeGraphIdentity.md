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
