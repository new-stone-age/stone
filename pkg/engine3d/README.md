# `pkg/engine3d` — Reusable Pure-Stone 3D PBR & glTF 2.0 Core

`pkg/engine3d` packages Stone's zero-C, zero-Rust 3D asset and scene core extracted from SOLSTICE 3D (`opus/stone-age-3d/`):

- **Pure-Stone glTF 2.0 (`.glb`) + PNG + JPEG PBR Loader** (`gltf.stone`, `png.stone`, `jpeg.stone`): Load sculpted Blender/Maya/Substance `.glb` meshes with normals, tangents, UVs, and embedded `baseColor`, `normalMap`, and ORM maps.
- **3D Math & Perspective Camera** (`engine3d.stone`): Column-major `Mat4` (`mat4_perspective`, `mat4_look_at`, `mat4_mul`), `Vec3`, and `OrbitCamera`.
- **6-Plane Gribb-Hartmann Frustum Culling** (`culling.stone`): Cull instanced entity batches before GPU upload.
- **Ray-AABB Picking & Sphere Colliders**: Built-in `ray_hits_aabb`, `spheres_overlap`, and `resolve_sphere_push`.

## Quick Start

```stone
use engine3d

pub fn main() -> i64 {
    entrust { Host } {
        match load_glb_file("opus/stone-age-3d/assets/boulder.glb") {
            .Ok(glb) => { Stdio.println("indices=${glb.indices.count}") },
            .Err(msg) => { Stdio.println(msg); return 1 },
        }
        let cam = orbit_camera(vec3(0.0, 0.0, 0.0), 0.6, 0.25, 14.0)
        let vp = orbit_view_proj(cam, 16.0 / 9.0)

        let mut sc = scene_new()
        scene_spawn(sc, 0, vec3(0.0, 0.0, 0.0), 1.0, 0.0)
        let visible = scene_visible_instances(sc, 0, vp, 0.5, 1.5)
        Stdio.println("visible instance bytes: ${visible.len()}")
    }
    0
}
```

## Verify

```sh
./bootstrap/bin/stone check --no-cache pkg/engine3d/engine3d.stone
./bootstrap/bin/stone test pkg/engine3d/engine3d.stone
```
