# 0071 — 3D objects for flat ones

User, 2026-12-02 (Fedora): "I wanna replace some flat objects with 3D ones. We can start with fences and gems."
Tomba! 2 (asked which title: "Tomba! 2").

## Design

Under a setting (default off), objects the game draws flat (sprites or single textured quads facing the camera) are
drawn as 3D models in their place: same position, size, facing and palette as the guest's draw, lit and depth-tested
with the world. Starting with fences and gems.

1. **Find them.** Which draws are the fences and the gems: their actor kinds or ground-list records, their draw
   sites, how they are placed and animated (a gem's spin or bob). Recorded in tomba2-decomp first.
2. **Models.** A 3D model per object, built from the guest's own texture art (the fence's planks and posts, the
   gem's facets and colours) so it matches the game's look.
3. **Draw.** The flat draw is replaced at its draw site by the model at the guest's place, through the same depth
   and interpolation path as the world (replayed in-betweens included).
4. **Setting.** Saved, default off; off draws exactly what the guest draws.

## Proof

A fence and a gem in A00, on and off, camera turning around them: on, they have depth and turn with the world; off,
unchanged.
