# CineStill 800T Halation References

These three decoded-JPEG references intentionally replace only the 800T cases
in the default grain-structure-enabled session suite. All original references
in `preview_grain_structure_v1` remain untouched. Tolerances remain max 8 and
mean 0.5 RGB8 levels. This records authored output, not physical calibration.

Captured with the HAL-02B implementation based on `967f6a2`, after the stock's
outer radius changed 24 -> 32, core/fringe weights became 0.65/1.70, and its
material bloom baseline changed 0.10 -> 0.06. New artist controls were neutral.

```powershell
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_session_tests.exe --800t-golden-audit test-outputs/800t-golden-audit
```

This audit compares all 24 cases against the OLD references and saves separate
candidates. It permits intentional 800T differences only; other cases still
enforce the original thresholds. Eighteen cases were exact. Three Velvia cases
retain the previously documented locality correction (max 4/7/7, mean
0.0292882/0.042934/0.028941). Three 800T deltas, ramp/bright/lowkey respectively:
max 15/9/28, mean 0.176979/0.822648/0.151380.

The bright and low-key candidate images were visually inspected, alongside
real night, reflection and portrait RAW renders. Only the three 800T PNGs were
copied into this directory; the all-stock record mode was not used. The legacy
grain-structure-disabled configuration is not rebaselined or qualified here.
