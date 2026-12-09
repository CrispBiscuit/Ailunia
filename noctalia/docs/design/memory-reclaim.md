# Memory: measured reclaim and the plugin VM ceiling

Numbers from the author's machine (Intel UHD iGPU, headless umbriel inside a
headless wlroots session, the real `~/.config/noctalia` with 11 enabled
plugins). PSS is `/proc/PID/smaps_rollup`.

## Where the memory is

| State | PSS | `Pss_File` | `Pss_Anon` |
|---|---|---|---|
| Idle | ~150 MB | 57 MB | 89 MB |
| Settings + launcher opened a few times | ~171 MB | 70 MB | 101 MB |
| After reclaim | ~131 MB | 31 MB | 97 MB |

`Pss_Anon` is high because an iGPU maps its buffers into the process. On a
discrete GPU the same shell reports far less anon memory.

## File-page reclaim (landed)

`memory_trim` scans `/proc/self/smaps` every 30 s, keeps only mappings with no
anonymous or swapped page, and drops the pages that `/proc/self/pagemap`
reports as present and file-backed. A copy-on-write page of a private file
mapping looks identical in smaps but must never be dropped: madvise would
restore the unrelocated file contents (`.data.rel.ro`, `.fini_array`) and the
next indirect call would crash.

| Measurement | Before | After | Delta |
|---|---|---|---|
| Idle PSS | 150 MB | 124 MB | −26 MB |
| After a panel burst | 171 MB | 131 MB | −40 MB |
| `Pss_File` steady state | 60 MB | 34 MB | −26 MB |

The sawtooth is expected: the pages that come back are the hot working set
(about 8 MB), the rest never returns.

A "quiet session" gate does not work: the bar clock redraws every second, so
the Wayland fd is never idle. Reclaim runs on a plain interval, and the main
loop wakes for the next deadline instead of on a fixed tick, so a quiet session
pays no extra wakeups.

## Rejected: smaller text cache

Lowering `CairoTextRenderer::kMaxCacheBytes` from 32 MiB to 8 MiB was measured
under the same workload: peak PSS −3 to −5 MB, and one sample higher than
baseline. The 32 MiB figure is a ceiling that normal surfaces never reach
(observed peak 10–14 MB), so the limit is not a lever.

## Rejected (for now): shared plugin VM

One Luau state per plugin instead of per entry, with a serial per-plugin
executor, keeps every plugin working (see `shared-plugin-vm.md`). Ceiling
measured with `noctalia msg plugins stats`:

| Setup | VMs | Luau heap |
|---|---|---|
| Idle (services only) | 11 | 9.4 MiB |
| Bar widgets instantiated | 19 | 14.8 MiB |

A bare VM costs 0.45–0.7 MiB, and only plugins with a bar widget plus a service
hold two VMs. Sharing therefore saves at most ~5 MiB for this plugin set, which
does not pay for the executor and the isolation change. `plugins stats` stays as
the way to re-measure when plugin counts grow.
