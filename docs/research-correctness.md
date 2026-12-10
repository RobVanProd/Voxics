# Research correctness check

Run the same command as the lightweight research GitHub Actions check:

```sh
bash scripts/run_research_correctness.sh
```

It configures a separate Release build at `build/research-correctness`,
explicitly opts into authored replay and the toy Gate 2 labs, and checks
that CTest registered those checks, the combined toy support replay CLI,
the [native shared-batch checkpoint](batch-checkpoint.md), and the ordinary regressions. It then
runs the full registered suite and the Python Cycle 6 assessment-contract
tests. It refuses an inventory that contains the rejected settled-pile
diagnostic. There is no wall-clock physics-performance threshold in this
job and no script writes a normal/default CMake configuration.

Requires a C++20 compiler, CMake/CTest and Python 3. For a custom tool
installation supply the `CMAKE` and `CTEST` executable paths; an optional
first argument selects another build directory. The runner does not
install packages or access the network.

[Voxics research correctness](../.github/workflows/research-correctness.yml)
is scoped to pushes to `research/sandbox-engine-bringup`. Its checkout is
read-only. The separate [Gate 1 timing workflow](../.github/workflows/gate1.yml)
was not changed: its historical strict fixture and failures are still
visible, and a correctness pass is not a timing-gate qualification.
This documentation and workflow do not modify simulation code,
default options, acceptance limits, or the rejected pile diagnostic.

## Original local receipt

The exact runner above completed a fresh Release cloud build:
**35/35 CTest cases and 10/10 Python assessment-contract tests passed**.
It found replay, the vertical gravity rule, and the planar bending
rule, and did not register the rejected pile. The inventory guard
also rejected synthetic examples with bending missing and with the
rejected executable hidden under another test name. The historical
Gate 1 workflow is byte-identical to the previous research commit.
These are local results, not a claim about any GitHub-hosted run.
