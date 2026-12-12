# Profiling the recomp: what is used and why

Everything here is free. Nothing was installed for the v0.5.x performance pass:
the tools below are either in the repo or already on the build host (LLVM via scoop).

| Tool | Licence | Status | Use |
|---|---|---|---|
| `runtime/src/sampler.c` (`ILLBLEED_SAMPLE_PROF=<file>`) | ours | in the repo | Suspends the emulation thread every `ILLBLEED_SAMPLE_US` (500 us), records PC + caller, symbolises at exit with dbghelp. Needs a build with symbols (`/Z7`, `/DEBUG`). No admin, no install. |
| `ILLBLEED_FRAME_LOG=<csv>` + `[frametime]` exit line (spg.c) | ours | in the repo | One row per vblank: work, SH-4, render (list / GPU wait), AICA, GD, vblank, pacing wait, interval, audio underruns. |
| `tools/perf_check.py` | ours | in the repo | Steady-play percentiles and underruns in real time, optionally with `--load N` busy threads. |
| clang-cl PGO + ThinLTO (`tools/pgo_build.py`) | LLVM: Apache-2.0 with LLVM exception | already on the host | `-fprofile-instr-generate`/`-use`, `llvm-profdata merge`, `lld-link`. |
| Windows Performance Recorder / Analyzer | Microsoft, free (Windows ADK) | not used | Context switches and DPCs under load. Kernel tracing needs an elevated prompt, so it is not part of the scripted checks. |
| Intel VTune Profiler | free, proprietary EULA | not installed | Not on winget; the built-in sampler answered the questions this pass asked. |
| Tracy | BSD-3-Clause | not vendored | Would allow zone timelines. The per-vblank CSV gave the same split without a client app. |
| RenderDoc | MIT | not used | GPU frame capture needs a window (`ILLBLEED_WINDOW=1`). |
| NVIDIA Nsight Graphics / Systems | free, proprietary | not used | Same window requirement. |
| PresentMon | MIT | not used | Present-to-present timing of the windowed build. |

## Rules that came out of the pass

* Measure in real time with `tools/perf_check.py`, at 16:9 x3, quiet and with `--load 2`.
  Check host load first (`Win32_Processor.LoadPercentage`) and redo noisy runs.
* Use `--env ILLBLEED_GPU_SYNC=1` to put the old synchronous GPU wait back for A/B, or
  `ILLBLEED_GPU_INFLIGHT=1` for one deferred render at a time (before render-inflight).
* `[vk] render fence wait X ms (GPU time Y ms; ...)` lines, the `[stall]`/`[stallwatch]` lines
  and the frame log's `gpu_time` column give each render's own GPU time (timestamps): a GPU
  time close to the wait means the GPU itself was slow (power state), not the queue.
* Profile with the sampler on a `/Z7 /DEBUG` build of the same source. Never use GPL tools' source.
