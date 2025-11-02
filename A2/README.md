
## Run
# A2 — DPF implementation and example

This directory contains a small, self-contained implementation of a Distributed Point Function (DPF) construction and a test harness in `gen_queries.cpp`.

## Purpose
- Testing implementation of a DPF: generate two keys that expand to additive shares of a point function with value `M` at position `alpha` and 0 elsewhere.
- Useful to exercise PRG-based key generation, tree traversal, and full-evaluation testing.

## Files
- `gen_queries.cpp` — DPF implementation (PRG, key generation, evaluation, and a full verification driver).

## Build
From the Assignment 2 directory compile with a modern C++ compiler:

```bash
g++ -std=c++17 -O2 -o gen_queries gen_queries.cpp
```

## Run
```bash
# Usage: ./gen_queries <DPF_size> <num_DPFs>
# Example: 8 positions (n=8), generate & test 1 DPF
./gen_queries 8 1
```

## What the program does
- For each test it picks a random `index` in `[0, n)` and a random small `value`.
- Calls `generateDPF(alpha, value, n)` which returns two `DPFKey`s (k0, k1).
- Calls `EvalFull(k0, k1, n, alpha, value, outputs)` which evaluates both keys across the domain, XORs the outputs to reconstruct the point function, and verifies correctness.
- Prints the test result and the full output vector.

## Key components (in `gen_queries.cpp`)
- **PRG**: `PRG(uint64_t s, bool t)` expands a 64-bit seed + advice bit into four values:
  - `sL, sR` (64-bit child seeds)
  - `tL, tR` (single-bit advice/control values)
  - Implementation detail: uses `std::mt19937_64` seeded with `s ^ (t ? CONST1 : CONST0)`.

- **`generateDPF(alpha, value, n)`**:
  - Builds the DPF correction words (`cw_s` and `cw_t`) across `L = log2(n)` levels.
  - Starts from two initial seeds (`k0.s`, `k1.s`) and advice bits (`k0.t`, `k1.t`) and updates them by expanding via PRG and applying correction words so that combined evaluation yields `value` at `alpha` and `0` elsewhere.

- **`evalDPF(k, index, n)`**:
  - Traverses the same `L`-level tree keyed by `index` bits (MSB → LSB), expanding the PRG at each step and applying correction words when the local advice bit is set.
  - Returns the leaf seed XORed with `cw_leaf` (the final correction) — this equals the party's share for that index.

- **`EvalFull(k0, k1, n, target, value, outputs)`**:
  - Evaluates both keys on all indices, XORs the two shares to reconstruct the function, fills `outputs`, and checks correctness at `target` and elsewhere.


## Output example
After a successful run you will see a line like:

```
Test Passed at index 2: 1234!!
Outputs: 0 0 1234 0 0 0 0 0
```

