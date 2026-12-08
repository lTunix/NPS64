# Vulkan library renderer

Local candidate 00.73 adds a library-only Vulkan renderer behind
`--vulkan-ui` / `NPS64_VULKAN_UI`. Physical library validation confirmed the improvement around 60 FPS; public
release preparation remains pending.
The accepted language commit is `44e26d9`; the new rasterizer is a separate change.

## Baseline and purpose

The physical PS4 log from 00.72 showed library samples near 30.5 FPS, with
31.6 ms spent drawing and about 1 ms presenting each frame. There was no 30 FPS
limit: the frontend already targets 60 Hz. These samples are retained locally in
`build/ui-vulkan/ps4-before.log`.

The new route records compact drawing commands on the CPU and rasterizes them
in a Vulkan compute shader. It covers the library background, 3D cartridge
shells, perspective-correct bilinear cover art, reflections, cached console
layers, Unicode text, buttons, library settings, library cheats, update dialogs,
and the insertion/zoom/fade animation. The CPU still projects the small
cartridge mesh and calculates polygon scanline bounds; it no longer shades
these surfaces pixel by pixel each frame. The console's unchanged geometry is
rasterized once into cached layers and composited on the GPU thereafter.

The in-game pause overlay retains its existing path. No N64 rendering, audio,
shader policy, resolution or performance tuning is changed. The 00.73 core
archive hash matches the uploaded 00.72 archive exactly.

## Ordering, memory and lifecycle

- `ui_gpu.comp` uses 8 × 8 invocations. CPU tile lists (32 × 16 pixels) retain
  painter order; one invocation owns each destination pixel, without atomics.
- Commands include bounded rectangles, masks, perspective quads, convex polygon
  spans, scene snapshots and launch transforms. Immutable texture copies are
  cached. Cover allocations have monotonic generations, so a recycled pointer
  cannot show the previous cover. Cache reset occurs only between completed
  frames, with bounded command, texture and tile capacities.
- Host-cached, host-coherent storage uses explicit HOST → COMPUTE and
  COMPUTE → HOST barriers and a completed fence before CPU/display use. Output
  buffers are acquired through the existing VideoOut retirement checks.
- Three Vulkan outputs can be registered directly with VideoOut. A copy route
  remains available when registration is unavailable. CPU rendering is the
  initialization fallback, reported explicitly in the log.
- The library owns a separate Vulkan device. It waits for GPU work, retires
  displayed buffers, and releases the device before ROM startup. On return to
  the library it creates a fresh context. It does not share a queue or replace
  the game's image, descriptor sets or synchronization.
- PS4 initialization keeps deferred GPU constructors, the compiler worker and
  the existing compute resource guard. These are checks, not a GPU watchdog.
- Public packaging rejects this experimental route until physical validation.

## Local validation

`tests/test_ui_vulkan.c` runs the real library against the CPU reference and
Vulkan. It covers an empty library, seven cartridges and reflections, a cover
replaced at the same address, all six languages, update dialog, launch camera
and full black fade, copy/direct-output paths, unavailable-loader fallback, three-buffer rotation, and
suspend/resume. `tests/compare_ui_vulkan.py` compares 18 rendered scenes.
Glyphs and dialogs must have no pixels differing by more than three intensity
levels; perspective-edge rounding has a narrowly bounded allowance. Raw
captures are converted to PNG after comparison to limit disk use.

Compile the embedded shader with:

```sh
python3 scripts/compile_ui_shader.py --glslang /path/to/glslang
```

In the project's `/work` native build environment, with a Vulkan ICD available:

```sh
bash scripts/test_ui_vulkan.sh
NPS64_FRONTEND_TEST_FLAGS=-DNPS64_VULKAN_UI bash scripts/test_frontend_settings.sh
bash scripts/test_library_launch.sh
bash scripts/test_covers.sh
```

The local hardware runner additionally exposes `/dev` and `/sys` into the build
container. `VK_DRIVER_FILES` selects the ICD. Address/undefined-behavior
sanitizers and Khronos validation with synchronization validation are used in
the GPU runs. The frontend integration test verifies entering/exiting a ROM,
live settings, cheats and the final black loading presentation with Vulkan UI
active. Local native timing is useful for comparison but does not establish
PS4 performance.

On PS4, confirm `[ui-vulkan] ready` and successful frame samples (not a CPU
fallback), then compare `[perf] state=library`, `[ui-vulkan]` recording/wait
costs and visible frame pacing. Test navigation, covers, languages, settings,
cancelled/repeated launch, return from games and exit. The 60 Hz target remains;
the user confirmed much smoother navigation at 60 FPS. Retrieved logs confirm
Vulkan direct VideoOut and library samples around 59.93–59.97 FPS. Some samples
during the session were lower, so this does not establish a 60 FPS minimum for
every transition. No public release has been authorized.
