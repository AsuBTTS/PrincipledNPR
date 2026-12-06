# Design

## Context

Issue #11 follows the asset and GPU study in Documentation/Eye/Research. The existing Material System owns source material preservation and per-slot binding. Rim and MatCap derive compatible source graphs, Toon processes supported shading families and Outline has independent execution. The Eye feature belongs to the same editor workspace.

## Goals / Non-Goals

Artists can distinguish the moving inner iris and pupil from the outer cornea and highlights, edit either eye, preview the effect and preserve the selected configuration in a new session. Existing rigging supplies animation. Eye material configuration does not author gaze control or blinking animation.

## Decisions

1. Use an explicit texture layout and an eye-local frame. A one-eye slot can use its own transform. A shared slot uses explicit UV-region/side data and separate left/right parameters. Runtime validates the axes and bone references before changing any slot. Profile supplies appearance and local sparse overrides resolve as explicit values. Binding geometry stays on the character.
2. Express the inner layer as a ray hit in units of iris radius. Flat uses original eye coordinates; straight Parallax computes the hit from the per-pixel view vector; Refracted bends it through an estimated outer normal. Iris and pupil share a hit, and the outer highlight stays independent. Use validity and bounded displacement at grazing angles and atlas borders. Study POM and physical geometry against the analytic path, including height-field self-occlusion and shell trade-offs.
3. Reuse material graph nodes for channel selection, sampling and composition around a reusable Eye function. Use custom shader code only for complex ray solving or iterative height-map traversal. Prefer compatible material derivation, preserving baseline color and additive contributions. Make native or incompatible shading inputs and resource constraints explicit.
4. Reuse profile storage, editor transactions, shared preview and runtime binding ownership. Check source links, resources and slot/eye layout before swaps. Disable or inherit preserves the original or cooperating material. External replacement takes priority over automatic restoration. A working cooked game reads saved material packages and needs no editor graph construction.
5. Build representative planar, curved and physical-layer cases. Compare the reference scene and additional project character where suitable. Validate shader compilation and GPU captures independently. Record cost by mode and resolution and include Editor, Game, Cook, regression and restart verification.

## Risks / Trade-offs

An X/Y tangent basis can vary across a curved mesh. Frame metadata and explicit texture layout protect analytic projection. Color textures with a baked pupil need a declared compatibility mode, while reliably independent pupil styling needs a dedicated mask or procedural shape. POM sample loops and two-eye region work have GPU cost. Eye-specific Substrate BSDF has dedicated inputs and compatibility requirements, so it is a benchmark rather than a fallback for arbitrary source graphs.
