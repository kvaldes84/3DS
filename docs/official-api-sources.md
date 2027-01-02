# Official API sources used by rendering telemetry

- libctru linear allocator: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/allocator/linear.h — `linearSpaceFree()`.
- libctru OS API: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/os.h — `osGetMemRegionFree()` and `MEMREGION_APPLICATION`.

Both APIs were checked against the current devkitPro/libctru headers on 2027-01-02.


## HUD and audio APIs

- Citro2D drawing primitives: https://github.com/devkitPro/citro2d/blob/master/include/c2d/base.h — `C2D_DrawLine()` and `C2D_DrawCircleSolid()` used by the bottom-screen minimap.
- libctru NDSP channel API: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/ndsp/channel.h — channel format, pause state and wave-buffer submission used by procedural race music.
