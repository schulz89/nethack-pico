# Memory qualification (after beta)

The short Pico H smoke tests leave headroom, but sampled allocator values
cannot rule out a short-lived peak, allocator fragmentation, or a deeper
call chain in a long run. Keep PSRAM out of the C heap budget.

1. Add opt-in allocation telemetry around malloc/calloc/realloc/free:
   requested size, exact live and reserved high-water marks, allocation
   failures, and the lowest largest-free-block value the allocator can report.
   Sample after level transitions and saves; run with stack watermarking
   and a guard below the core-0 stack. Log over UART, not into the active save.
2. Automate seeded runs on hardware: explore the Mines, Sokoban, Quest,
   Castle and endgame; stress travel/pathfinding, large inventories,
   floor piles, pets, monsters and light sources. Revisit levels and
   repeat save → reset → restore to expose fragmentation and leaks.
   Keep the seeds and command traces for new high-water marks.
3. Sweep an artificial heap limit downward and inject allocation failures
   during level generation, transitions and saves. Verify that errors do
   not corrupt an existing save or leave a partial save looking valid.
   Treat save interruption and out-of-space tests as separate cases.
4. Before expanding the supported workload, require zero allocation
   failures in the stress suite and keep a documented SRAM margin for the
   largest request and deepest stack measured. If margins are tight,
   remove avoidable buffers or test Pico 2 before restructuring the engine.

Publish the workload, seed, build ID, stack/heap peaks and the largest
successful allocation. This provides a regression budget, not a proof
that every possible campaign fits.
