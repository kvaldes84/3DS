# Official API sources used by rendering telemetry

- libctru linear allocator: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/allocator/linear.h — `linearSpaceFree()`.
- libctru OS API: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/os.h — `osGetMemRegionFree()` and `MEMREGION_APPLICATION`.

Both APIs were checked against the current devkitPro/libctru headers on 2027-01-02.
