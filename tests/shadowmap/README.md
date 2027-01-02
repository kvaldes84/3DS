# PICA200 Shadow Map Probe

This is an isolated diagnostic homebrew, not part of the ArcadeRacer game.

It exercises the PICA200 shadow path in two stages:

1. Creates a VRAM-backed `GPU_TEX_SHADOW_2D` texture and a render target with a separate depth buffer.
2. Draws a caster triangle into that target using `GPU_FRAGOPMODE_SHADOW` and `C3D_FragOpShadow`.
3. Samples the resulting texture with `C3D_TexShadowParams` at two different receiver depth references.

The top screen shows two panels sampling the same shadow texel: green uses a nearer depth reference and red a farther one. The expected light/shadow relationship is deliberately left visible for hardware/emulator confirmation rather than assumed by the test.

Build from the repository root with:

```sh
make -C tests/shadowmap clean
make -C tests/shadowmap -j2
```

The CI build verifies that the test program and PICA shader compile. It does not prove the rendered compare result; that requires running `ShadowMapProbe.3dsx` in Azahar or on a New Nintendo 3DS XL.
