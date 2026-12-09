# Shared plugin VM (fully compatible memory lever)

Status: design. Target: keep plugin API 60 and every existing plugin working.

## Goal

One `lua_State` per plugin (`author/plugin`) instead of one per entry
(`author/plugin:entry`). Entries keep their own globals, `require` cache and
settings; only the Luau runtime, stdlib and allocator are shared.

Expected: 4-8 MiB PSS on a 20-plugin setup. No plugin source change, no API
change.

## Current structure (verified against main @ 6465dad)

- `ScriptRuntime` owns `std::unique_ptr<LuauHost> host` (`script_runtime.cpp:300`),
  created in `processLoad()` (`:959`), destroyed in `teardownHost()`.
- `LuauHost` ctor: `lua_newstate(&LuauHost::allocate, this)` -> `m_mainState`,
  `luaL_openlibs`, `registerNoctaliaLib`, `luaL_sandbox`, then
  `m_thread = lua_newthread(m_mainState)` + `luaL_sandboxthread`. User code runs
  in `m_thread`.
- Per host: `m_moduleCache` (per-VM), `m_memoryUsed`, `m_hostId`,
  `m_runtimeName`, `pluginDir`, settings binding context.
- Manifest entry kinds (7): Widget, Panel, Shortcut, DesktopWidget,
  LauncherProvider, Service, Layer. One entry = one runtime = one VM.
- Async results are already dispatched by `hostId`
  (`AsyncCommandResultHandler(std::uint64_t hostId, ...)`), so cross-entry
  routing in a shared state needs no protocol change.

## The hard constraint

`ScriptWorkerPool` is a global 4-thread pool with no affinity
(`script_worker_pool.h`). Luau states are not thread-safe. Today isolation is
free because each runtime owns its state. With a shared state, two entries of
the same plugin can run on two workers at once -> corruption.

Decision: add per-plugin serial execution. `postSerialized(pluginId, task)`
enqueues onto a per-plugin FIFO drained by one worker; the state is then only
touched by one task at a time. A per-plugin mutex is the fallback if the FIFO
breaks the existing synchronous waits in `teardownHost()`.

## Touch points

1. `luau_host.h/.cpp`: split into
   - `LuauState` (refcounted, per plugin): `m_mainState`, allocator callback,
     stdlib, `require` VM function, per-entry registry, shared ceiling.
   - `LuauHost` (per entry): keeps `m_thread`, env, `m_moduleCache`, settings,
     `m_runtimeName`/`m_hostId`. `state()` still returns the entry thread.
2. Allocator/budget: `lua_callbacks(m_mainState)->userdata` must become the
   `LuauState` (not a host). Interrupt/budget lookup goes through a registry
   keyed by `m_thread` lightuserdata. `budgetInterrupt` resolves the owning
   entry from that key.
3. Memory ceiling: 128 MiB is per VM today. Shared state gets a per-plugin
   ceiling (`N * 128 MiB` capped, e.g. 256 MiB). Per-entry attribution is not
   observable through the Luau allocator; expose per-plugin only.
4. `script_runtime.cpp`: `processLoad()` attaches to the plugin's `LuauState`
   instead of creating a state; `teardownHost()` detaches the entry and only
   destroys the state when the last entry goes away.
5. `ScriptWorkerPool`: `postSerialized(pluginId, task)` + per-plugin queue.

## Semantics to keep

- `require`: keep the module cache **per entry** even in a shared state, so two
  entries still get distinct module instances. Identical code paths, no plugin
  can observe the sharing.
- `noctalia.state`: already scoped by `pluginId`; unchanged.
- Hot reload of one entry must not disturb another entry's globals or
  coroutines.
- `m_hostId` stays per entry (async routing, logs, timeouts, error budgets).

## Stages

0. Instrumentation: per-plugin/per-entry heap accounting in the host; report in
   `noctalia plugins` diagnostics. Gives the real gain number before any
   refactor.
1. `LuauState` extraction with refcount, single entry per state (no behaviour
   change). Ship behind `-Dshared_plugin_vm=false`.
2. Per-plugin serial executor.
3. Enable sharing for plugins whose entries are all non-blocking; keep the flag
   per plugin in the manifest for opt-out.
4. Measure, then propose upstream.

## Test matrix

- `ai-usagebar-rotate` (bar + panel + service, three entries) and `liuguang`
  (panel + service): open both surfaces, hot-reload one entry, verify the other
  keeps state.
- All 7 entry kinds instantiated at least once.
- Plugin that throws / hits the memory ceiling: only its entry goes unhealthy.
- Remove a plugin at runtime: state torn down once, no dangling thread refs.
