# TETRA32 emulator tests

From the TETRA32 folder, build and run [the tests](tetra32_tests.cpp) in PowerShell:

```powershell
cd 'C:\Users\petaz\Documents\TETRA32\TETRA32'
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror tetra32_tests.cpp -o tetra32_tests.exe
if ($LASTEXITCODE -eq 0) { .\tetra32_tests.exe }
```

Expected output: `PASS: 6 TETRA32 test groups`

- **Countdown:** Calls a function, loops, stores the result, returns, halts, and checks reset.
- **Memory:** Checks byte, halfword, and word accesses, little-endian layout, and writes to `R0`.
- **Arithmetic:** Checks wraparound, division, logic, shifts, and flag preservation.
- **Branches:** Checks all six conditions after a comparison.
- **Faults:** Checks fault reasons, the faulting PC, and state preservation.
- **Address wraparound:** Checks that `0xFFFFFFFC + 4` reads from address zero.
